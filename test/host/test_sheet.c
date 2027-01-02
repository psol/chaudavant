// SPDX-License-Identifier: MPL-2.0
// La feuille : annuler et rétablir (SAI-04, SAI-12), prise commandée à la main (AFF-15), fonctions à portée (AFF-16), un
// critère à la fois. La logique et le dessin ensemble : le test lit les textes dessinés et touche des points de l'écran.
// Les places viennent de specs/screen_design.md. Il est 12:00.
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "app_scene.h"
#include "screen.h"
#include "unity.h"

enum { UNDO, REDO, PLUG, LOCK, ROW_COUNT };
#define ROW_Y(row) (702 + 70 * (row))
#define BUTTON_X 459

static uint8_t bits[PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)];
static page_t page = {SCREEN_WIDTH, SCREEN_HEIGHT, bits};
static targets_t targets;
static char texts[ROW_COUNT][80], buttons[ROW_COUNT][30], title[30];

// Chaque texte passe d'abord par le test.
void __real_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink);
void __wrap_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink);
void __wrap_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink)
{
    __real_paint_text(to, font, text, x, y, align, ink);
    if (y < 50) {
        strcpy(title, text);
    }
    for (int row = 0; row < ROW_COUNT; row++) {
        if (abs(y - ROW_Y(row)) < 20) {
            strcpy(x < SCREEN_WIDTH / 2 ? texts[row] : buttons[row], text);
        }
    }
}

static void draw(void)
{
    memset(texts, 0, sizeof(texts));
    memset(buttons, 0, sizeof(buttons));
    view_t view = scene_view();
    screen_draw(&view, &page, &targets);
}

// Un appui sur l'écran à jour.
static void touch(int x, int y)
{
    draw();
    scene_do(screen_action_at(&targets, x, y));
    scene_do_type(ACTION_LIFT);
    draw();
}

static void press(int row)
{
    touch(BUTTON_X, ROW_Y(row));
}

static bool reacts(int row)
{
    return screen_action_at(&targets, BUTTON_X, ROW_Y(row)).type == ACTION_BUTTON;
}

#define ASSERT_ROW(row, text, button) do { \
        draw(); \
        TEST_ASSERT_EQUAL_STRING(text, texts[row]); \
        TEST_ASSERT_EQUAL_STRING(button, buttons[row]); \
    } while (0)
#define ASSERT_SHEET(open) TEST_ASSERT_EQUAL_INT(open ? CONTROL_SHEET : CONTROL_NONE, scene_view().control)

static void settle(void)
{
    scene_answer();
    scene_wait(CONFIRMATION_MS);
}

static void open_sheet(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    ASSERT_SHEET(true);
}

static void close_sheet(void)
{
    scene_do_type(ACTION_WHEEL_DOWN);
    ASSERT_SHEET(false);
}

void setUp(void)
{
    scene_init();
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    settle();
}

void tearDown(void)
{
}

static void set_start(int slot, int minute)
{
    scene_touch_hour(slot, false);
    scene_turn_dial(minute);
    scene_wait(DIAL_DELAY_MS);
}

static const program_t *program(void)
{
    return &scene.state.program;
}

// Trois actions. `steps` reçoit le programme avant chacune, et après la dernière.
static void do_three(program_t steps[4])
{
    steps[0] = *program();
    scene_touch_day(1);
    scene_touch_slot(TIGRE);
    steps[1] = *program();
    set_start(MUSIQUE, AT(17, 15));
    steps[2] = *program();
    scene_touch_day(2);
    scene_touch_slot(LONG);
    steps[3] = *program();
}

// Annuler et rétablir ----------------------------------------------------------------------------------

static void send(void)
{
    scene_wait(SEND_DELAY_MS);
    settle();
}

static void test_SAI_04_1_undoing_gives_back_slots_choices_and_plug(void)
{
    for (int hour = 0; hour < 2; hour++) {
        setUp();
        program_t before = *program();
        schedule_t tasks = scene.plug.schedule;
        if (hour) {
            set_start(MUSIQUE, AT(17, 15));
        } else {
            scene_touch_slot(MUSIQUE);
        }
        send();
        TEST_ASSERT_FALSE(schedule_equal(&tasks, &scene.plug.schedule));
        open_sheet();
        press(UNDO);
        send();
        TEST_ASSERT_TRUE(program_equal(&before, program()));
        TEST_ASSERT_TRUE(schedule_equal(&tasks, &scene.plug.schedule));
    }
}

static void test_SAI_04_2_actions_are_undone_from_the_last(void)
{
    program_t steps[4];
    do_three(steps);
    open_sheet();
    for (int i = 2; i >= 0; i--) {
        press(UNDO);
        TEST_ASSERT_TRUE(program_equal(&steps[i], program()));
    }
}

static void test_SAI_04_8_twenty_actions_are_kept(void)
{
    for (int i = 0; i < HISTORY_SIZE + 5; i++) {
        scene_touch_slot(LONG);
    }
    open_sheet();
    draw();
    int count = 0;
    for (; reacts(UNDO); count++) {
        press(UNDO);
    }
    TEST_ASSERT_EQUAL_INT(20, count);
}

// Le 13 janvier 2027 est un mercredi.
static void test_SAI_04_3_the_screen_names_the_action(void)
{
    open_sheet();
    ASSERT_ROW(UNDO, "", "Annuler");
    close_sheet();
    static const char *const REMOVED[] = {"Aujourd’hui : Tigre retiré", "Demain : Tigre retiré", "Vendredi : Tigre retiré"};
    static const char *const CHOSEN[] = {"Aujourd’hui : Tigre choisi", "Demain : Tigre choisi", "Vendredi : Tigre choisi"};
    for (int day = 0; day < 3; day++) {
        scene_touch_day(day);
        for (int i = 0; i < 2; i++) {
            scene_touch_slot(TIGRE);
            open_sheet();
            ASSERT_ROW(UNDO, i ? CHOSEN[day] : REMOVED[day], "Annuler");
            close_sheet();
        }
    }
    set_start(TIGRE, AT(6, 5));
    open_sheet();
    ASSERT_ROW(UNDO, "Tigre : 6:05 à 11:00", "Annuler");
}

// Annulée, l'action garde son texte : c'est elle qui sera rétablie.
static void test_SAI_12_3_the_screen_names_the_action(void)
{
    scene_touch_day(2);
    scene_touch_slot(TIGRE);
    set_start(MUSIQUE, AT(17, 15));
    open_sheet();
    ASSERT_ROW(REDO, "", "Rétablir");
    press(UNDO);
    ASSERT_ROW(REDO, "Musique : 17:15 à 19:00", "Rétablir");
    ASSERT_ROW(UNDO, "Vendredi : Tigre retiré", "Annuler");
    press(UNDO);
    ASSERT_ROW(REDO, "Vendredi : Tigre retiré", "Rétablir");
    ASSERT_ROW(UNDO, "", "Annuler");
}

static void check_shown_day(int row)
{
    TEST_ASSERT_TRUE(row == UNDO || row == REDO);
    touch(54 + 72 * 5, 592); // Un autre jour, dans le semainier de la feuille.
    TEST_ASSERT_EQUAL_STRING("Lundi", title);
    press(row);
}

static void test_SAI_04_4_the_day_of_the_action_is_shown(void)
{
    scene_touch_day(2);
    scene_touch_slot(TIGRE);
    open_sheet();
    check_shown_day(UNDO);
    TEST_ASSERT_EQUAL_STRING("Vendredi", title);
}

static void test_SAI_12_4_the_day_of_the_action_is_shown(void)
{
    scene_touch_day(2);
    scene_touch_slot(TIGRE);
    open_sheet();
    press(UNDO);
    check_shown_day(REDO);
    TEST_ASSERT_EQUAL_STRING("Vendredi", title);
}

// Musique est choisie tous les jours, Long seulement demain.
static void check_day_of_an_hour(int row)
{
    for (int slot = MUSIQUE; slot <= LONG; slot += LONG - MUSIQUE) {
        setUp();
        scene_touch_day(1);
        if (slot == LONG) {
            scene_touch_slot(LONG);
        }
        set_start(slot, slot == LONG ? AT(14, 0) : AT(17, 0));
        open_sheet();
        if (row == REDO) {
            press(UNDO);
        }
        check_shown_day(row);
        TEST_ASSERT_EQUAL_STRING(slot == LONG ? "Demain" : "Lundi", title);
    }
}

static void test_SAI_04_4_an_hour_keeps_the_day_if_the_slot_is_chosen(void)
{
    check_day_of_an_hour(UNDO);
}

static void test_SAI_12_4_an_hour_keeps_the_day_if_the_slot_is_chosen(void)
{
    check_day_of_an_hour(REDO);
}

// Deux actions, dont une annulée : chaque ligne a la sienne.
static void undo_one_of_two(void)
{
    scene_touch_day(2);
    scene_touch_slot(TIGRE);
    scene_touch_slot(MUSIQUE);
    open_sheet();
    press(UNDO);
    draw();
}

static void check_only_deep_sleep_forgets(int row)
{
    undo_one_of_two();
    touch(54, 592); // Un autre jour, la feuille, un message : tout se garde.
    close_sheet();
    open_sheet();
    draw();
    TEST_ASSERT_TRUE(reacts(row));
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    scene_do_type(ACTION_WHEEL_DOWN);
    open_sheet();
    draw();
    TEST_ASSERT_FALSE(reacts(row));
    TEST_ASSERT_EQUAL_STRING("", texts[row]);
}

static void test_SAI_04_5_only_deep_sleep_forgets(void)
{
    check_only_deep_sleep_forgets(UNDO);
}

static void test_SAI_12_5_only_deep_sleep_forgets(void)
{
    check_only_deep_sleep_forgets(REDO);
}

static bool is_gray(int row)
{
    // Le damier efface un pixel sur deux du trait du haut, à gauche du coin arrondi.
    int black = 0, y = ROW_Y(row) - 26;
    for (int x = 440; x < 480; x++) {
        black += paint_is_black(&page, x, y);
    }
    TEST_ASSERT_TRUE(black == 20 || black == 40);
    return black == 20;
}

static void check_nothing_left(int row)
{
    open_sheet();
    program_t before = *program();
    draw();
    TEST_ASSERT_TRUE(is_gray(row));
    press(row);
    TEST_ASSERT_TRUE(program_equal(&before, program()));
    ASSERT_SHEET(true);
    close_sheet();
    undo_one_of_two();
    TEST_ASSERT_FALSE(is_gray(row));
    press(row);
    TEST_ASSERT_TRUE(is_gray(row));
}

static void test_SAI_04_6_nothing_to_undo_shows(void)
{
    check_nothing_left(UNDO);
}

static void test_SAI_12_6_nothing_to_redo_shows(void)
{
    check_nothing_left(REDO);
}

static void test_SAI_12_1_redoing_gives_back_slots_choices_and_plug(void)
{
    for (int hour = 0; hour < 2; hour++) {
        setUp();
        if (hour) {
            set_start(MUSIQUE, AT(17, 15));
        } else {
            scene_touch_slot(MUSIQUE);
        }
        send();
        program_t after = *program();
        schedule_t tasks = scene.plug.schedule;
        open_sheet();
        press(UNDO);
        send();
        TEST_ASSERT_FALSE(schedule_equal(&tasks, &scene.plug.schedule));
        press(REDO);
        send();
        TEST_ASSERT_TRUE(program_equal(&after, program()));
        TEST_ASSERT_TRUE(schedule_equal(&tasks, &scene.plug.schedule));
    }
}

static void test_SAI_12_2_actions_are_redone_from_the_last_undone(void)
{
    program_t steps[4];
    do_three(steps);
    open_sheet();
    for (int i = 0; i < 3; i++) {
        press(UNDO);
    }
    for (int i = 1; i <= 3; i++) {
        press(REDO);
        TEST_ASSERT_TRUE(program_equal(&steps[i], program()));
    }
}

static void test_SAI_12_8_a_new_change_forgets_what_could_be_redone(void)
{
    undo_one_of_two();
    TEST_ASSERT_TRUE(reacts(REDO));
    close_sheet();
    scene_touch_slot(LONG);
    open_sheet();
    ASSERT_ROW(REDO, "", "Rétablir");
    TEST_ASSERT_FALSE(reacts(REDO));
}

// Un appui lu avant que l'écran montre la suite : il visait l'action déjà annulée.
static void check_stale_press(int row)
{
    program_t steps[4];
    do_three(steps);
    open_sheet();
    if (row == REDO) {
        press(UNDO);
        press(UNDO);
    }
    draw();
    targets_t old = targets;
    for (int i = 0; i < 3; i++) {
        scene_do(screen_action_at(&old, BUTTON_X, ROW_Y(row)));
        scene_do_type(ACTION_LIFT);
        TEST_ASSERT_TRUE(program_equal(&steps[2], program()));
    }
    press(row);
    TEST_ASSERT_TRUE(program_equal(&steps[row == UNDO ? 1 : 3], program()));
}

static void test_SAI_04_7_only_the_named_action_is_undone(void)
{
    check_stale_press(UNDO);
}

static void test_SAI_12_7_only_the_named_action_is_redone(void)
{
    do_three((program_t[4]){0});
    setUp();
    check_stale_press(REDO);
}

// Le même bouton, dans le bandeau.
static void test_SAI_04_7_the_band_undoes_only_the_named_action(void)
{
    scene_touch_slot(MUSIQUE);
    program_t before = *program();
    scene_touch_slot(OBJECTIF);
    draw();
    targets_t old = targets;
    for (int i = 0; i < 2; i++) {
        scene_do(screen_action_at(&old, BUTTON_X, 915));
        scene_do_type(ACTION_LIFT);
        TEST_ASSERT_TRUE(program_equal(&before, program()));
    }
}

// Prise commandée à la main ------------------------------------------------------------------------------

// Une plage en cours, ou aucune, puis le bouton de la prise. Le contrôleur dort.
static void press_the_plug(bool during_a_slot)
{
    setUp();
    if (during_a_slot) {
        scene_touch_slot(OBJECTIF);
        send();
    }
    scene_wait(LOCK_DELAY_MS);
    scene_press_plug_button();
    scene_wake(ACTION_WOKEN_BY_WHEEL);
}

static void test_AFF_15_1_a_plug_on_by_hand_can_be_turned_off(void)
{
    press_the_plug(false);
    settle();
    ASSERT_SHEET(true);
    ASSERT_ROW(PLUG, "Prise allumée manuellement", "Éteindre");
    press(PLUG);
    settle();
    TEST_ASSERT_FALSE(scene.plug.on);
    ASSERT_ROW(PLUG, "Prise éteinte", "Allumer 1 h");
}

static void test_AFF_15_2_a_plug_off_by_hand_can_be_turned_back_on(void)
{
    press_the_plug(true);
    settle();
    ASSERT_SHEET(true);
    ASSERT_ROW(PLUG, "Prise éteinte manuellement", "Rallumer");
    press(PLUG);
    settle();
    TEST_ASSERT_TRUE(scene.plug.on);
    ASSERT_ROW(PLUG, "Prise allumée", "Éteindre");
}

static void test_AFF_15_3_the_controller_gives_the_same_text(void)
{
    open_sheet();
    ASSERT_ROW(PLUG, "Prise éteinte", "Allumer 1 h");
    press(PLUG);
    settle();
    ASSERT_ROW(PLUG, "Prise allumée manuellement", "Éteindre");
    close_sheet();
    scene_wait(LOCK_DELAY_MS);
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    settle();
    ASSERT_SHEET(true); // Proposé au réveil, comme pour le bouton de la prise.
    press(PLUG);
    settle();
    close_sheet();
    scene_touch_slot(OBJECTIF);
    send();
    open_sheet();
    press(PLUG);
    settle();
    ASSERT_ROW(PLUG, "Prise éteinte manuellement", "Rallumer");
}

static void test_AFF_15_4_a_gesture_that_follows_the_schedule_says_nothing(void)
{
    press_the_plug(false);
    scene_press_plug_button();
    settle();
    ASSERT_SHEET(false);
    open_sheet();
    ASSERT_ROW(PLUG, "Prise éteinte", "Allumer 1 h");
}

static void test_AFF_15_5_the_shown_day_does_not_matter(void)
{
    press_the_plug(false);
    scene_touch_day(3);
    settle();
    ASSERT_SHEET(true);
    for (int day = 0; day < DAY_COUNT; day++) {
        touch(54 + 72 * day, 592);
        ASSERT_ROW(PLUG, "Prise allumée manuellement", "Éteindre");
    }
}

static void test_AFF_15_6_proposed_once_after_waking_up(void)
{
    press_the_plug(false);
    ASSERT_SHEET(false);
    scene_touch_slot(MUSIQUE); // Il a déjà commencé, et un cadran est ouvert.
    scene_touch_hour(LONG, false);
    scene_turn_dial(AT(14, 15));
    scene_answer();
    ASSERT_SHEET(true);
    TEST_ASSERT_FALSE(slot_is_active(program(), MUSIQUE, 0));
    TEST_ASSERT_EQUAL_INT(AT(14, 15), program()->slots[LONG].span.start);
    close_sheet();
    scene_wait(SEND_DELAY_MS);
    settle();
    ASSERT_SHEET(false);
}

static void test_AFF_15_6_a_problem_comes_first(void)
{
    press_the_plug(false);
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    settle();
    TEST_ASSERT_EQUAL_INT(BAND_BATTERY, scene_view().band);
    scene_do_type(ACTION_ELSEWHERE); // Le message est ignoré.
    scene_do_type(ACTION_LIFT);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    ASSERT_SHEET(false);
}

static void test_AFF_15_7_the_text_follows_the_schedule(void)
{
    press_the_plug(false);
    settle();
    scene_wait_until(17, 57); // Plus tard, un écart serait mis sur le compte des horloges.
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    settle();
    scene_wait_until(17, 58);
    scene_wait(30000);
    ASSERT_ROW(PLUG, "Prise allumée manuellement", "Éteindre");
    touch(54, 592); // L'écran reste déverrouillé.
    scene_wait_until(18, 0); // Musique commence.
    ASSERT_ROW(PLUG, "Prise allumée", "Éteindre");
    ASSERT_SHEET(true);
}

static void test_AFF_15_8_nothing_in_deep_sleep(void)
{
    press_the_plug(false);
    settle();
    ASSERT_SHEET(true);
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    TEST_ASSERT_TRUE(scene.plug.on);
    static uint8_t by_hand[sizeof(bits)];
    draw();
    memcpy(by_hand, bits, sizeof(bits));
    setUp(); // La même chose, sans geste.
    scene_wait(LOCK_DELAY_MS);
    draw();
    TEST_ASSERT_EQUAL_MEMORY(by_hand, bits, sizeof(bits));
}

static void test_AFF_15_9_the_schedule_stays(void)
{
    press_the_plug(true);
    settle();
    program_t before = *program();
    schedule_t tasks = scene.plug.schedule;
    press(PLUG);
    settle();
    press(PLUG);
    settle();
    TEST_ASSERT_FALSE(scene.plug.on);
    TEST_ASSERT_TRUE(program_equal(&before, program()));
    TEST_ASSERT_TRUE(schedule_equal(&tasks, &scene.plug.schedule));
    scene_wait_until(18, 1); // Musique.
    TEST_ASSERT_TRUE(scene.plug.on);
}

static void test_AFF_15_10_the_screen_shows_the_order_then_its_result(void)
{
    press_the_plug(false);
    settle();
    for (int on = 0; on < 2; on++) {
        press(PLUG);
        ASSERT_ROW(PLUG, "Synchronisation…", "");
        TEST_ASSERT_EQUAL_INT(CENTER_TEXT_SYNCING, scene_view().center_text);
        scene_answer();
        TEST_ASSERT_EQUAL_INT(on ? CENTER_TEXT_PLUG_ON : CENTER_TEXT_PLUG_OFF, scene_view().center_text);
        ASSERT_ROW(PLUG, on ? "Prise allumée manuellement" : "Prise éteinte", on ? "Éteindre" : "Allumer 1 h");
        scene_wait(CONFIRMATION_MS);
    }
}

// Un second appui avant que l'écran ait retiré le bouton.
static void test_EXE_05_a_fast_double_press_gives_one_order(void)
{
    open_sheet();
    draw();
    targets_t old = targets;
    int exchanges = scene.exchanges;
    for (int i = 0; i < 2; i++) {
        scene_do(screen_action_at(&old, BUTTON_X, ROW_Y(PLUG)));
        scene_do_type(ACTION_LIFT);
    }
    settle();
    TEST_ASSERT_TRUE(scene.plug.on);
    TEST_ASSERT_EQUAL_INT(exchanges + 1, scene.exchanges);
    TEST_ASSERT_EQUAL_INT(EXCHANGE_NONE, scene.state.exchange.phase);
}

// Les autres textes de la prise ----------------------------------------------------------------------------

static void test_AFF_16_the_plug_line_says_each_problem(void)
{
    view_t view = scene_view();
    const struct {
        plug_line_t line;
        const char *text;
    } CASES[] = {{PLUG_LINE_NO_TIME, "Heure inconnue"}, {PLUG_LINE_NO_PLUG, "Aucune prise en service"},
                 {PLUG_LINE_TURNS_ON, "La prise va s’allumer"}, {PLUG_LINE_TURNS_OFF, "La prise va s’éteindre"}};
    view.control = CONTROL_SHEET;
    for (int i = 0; i < 4; i++) {
        view.plug_line = CASES[i].line;
        view.plug_button = i ? BUTTON_NONE : BUTTON_RETRY;
        memset(buttons, 0, sizeof(buttons));
        screen_draw(&view, &page, &targets);
        TEST_ASSERT_EQUAL_STRING(CASES[i].text, texts[PLUG]);
        TEST_ASSERT_EQUAL_STRING(i ? "" : "Réessayer", buttons[PLUG]);
        TEST_ASSERT_EQUAL(!i, reacts(PLUG));
    }
}

// La dernière réponse date de 12:00.
static void test_AFF_16_the_plug_line_says_since_when_the_plug_is_unreachable(void)
{
    static const char *const TEXTS[] = {"Prise inaccessible depuis 12:00", "Prise inaccessible depuis hier",
                                        "Inaccessible depuis 2 jours"};
    for (int day = 0; day < 3; day++) {
        setUp();
        for (int i = 0; i < day; i++) {
            scene_wait_until(11, 0);
        }
        if (scene.state.exchange.phase != EXCHANGE_RUNNING) {
            scene_wait(LOCK_DELAY_MS);
            scene_wake(ACTION_WOKEN_BY_WHEEL);
        }
        scene_fail(false);
        if (!scene.state.screen.unlocked) {
            scene_do_type(ACTION_WHEEL_DOWN);
            scene_fail(false);
        }
        open_sheet();
        ASSERT_ROW(PLUG, TEXTS[day], "Réessayer");
    }
}

// Fonctions à portée ---------------------------------------------------------------------------------------

static bool any_button(void)
{
    for (int i = 0; i < targets.count; i++) {
        if (targets.targets[i].action.type == ACTION_BUTTON) {
            return true;
        }
    }
    return false;
}

static void test_AFF_16_1_the_everyday_screen_does_not_show_them(void)
{
    scene_touch_slot(MUSIQUE); // Il y a de quoi annuler.
    draw();
    TEST_ASSERT_FALSE(any_button());
}

static void test_AFF_16_2_one_gesture_opens_and_one_closes(void)
{
    open_sheet();
    draw();
    for (int row = 0; row < ROW_COUNT; row++) {
        TEST_ASSERT_NOT_EQUAL(0, buttons[row][0]);
    }
    close_sheet();
    draw();
    TEST_ASSERT_FALSE(any_button());
}

static bool ring_is_black(int center_x, int center_y, float minute, float radius)
{
    float angle = minute * (float)M_PI / 360;
    return paint_is_black(&page, lroundf(center_x + radius * sinf(angle)), lroundf(center_y - radius * cosf(angle)));
}

static void test_AFF_16_3_the_slots_and_the_week_stay_visible(void)
{
    scene_touch_day(1);
    scene_touch_slot(LONG);
    open_sheet();
    draw();
    TEST_ASSERT_EQUAL_STRING("Demain", title);
    TEST_ASSERT_TRUE(ring_is_black(270, 298, AT(10, 0), 172)); // Tigre, le matin.
    TEST_ASSERT_TRUE(ring_is_black(270, 298, AT(3, 30), 219)); // Long, l'après-midi.
    TEST_ASSERT_TRUE(ring_is_black(270, 298, AT(6, 30), 219)); // Musique.
    TEST_ASSERT_TRUE(ring_is_black(270, 298, AT(11, 31), 172)); // Les bords d'Objectif, pas choisie,
    TEST_ASSERT_FALSE(ring_is_black(270, 298, AT(0, 45), 219)); // et son intérieur.
    for (int day = 0; day < DAY_COUNT; day++) {
        TEST_ASSERT_TRUE(ring_is_black(54 + 72 * day, 592, AT(10, 0), 13));
        TEST_ASSERT_EQUAL(day == 1, ring_is_black(54 + 72 * day, 592, AT(3, 30), 23));
        TEST_ASSERT_EQUAL_INT(day, screen_action_at(&targets, 54 + 72 * day, 592).day);
    }
}

static void test_AFF_16_4_opening_and_closing_changes_nothing(void)
{
    program_t before = *program();
    int exchanges = scene.exchanges, revision = scene.plug.revision;
    bool on = scene.plug.on;
    for (int i = 0; i < 3; i++) {
        open_sheet();
        touch(150, ROW_Y(i)); // À côté des boutons.
        close_sheet();
    }
    scene_wait(SEND_DELAY_MS);
    TEST_ASSERT_TRUE(program_equal(&before, program()));
    TEST_ASSERT_EQUAL_INT(exchanges, scene.exchanges);
    TEST_ASSERT_EQUAL_INT(revision, scene.plug.revision);
    TEST_ASSERT_EQUAL(on, scene.plug.on);
}

static void test_AFF_16_5_available_when_the_plug_is_unreachable(void)
{
    scene_touch_slot(MUSIQUE);
    scene_wait(SEND_DELAY_MS);
    scene_fail(false);
    open_sheet();
    ASSERT_ROW(PLUG, "Prise inaccessible depuis 12:00", "Réessayer");
    ASSERT_ROW(UNDO, "Aujourd’hui : Musique retiré", "Annuler");
    TEST_ASSERT_TRUE(is_gray(UNDO));
    TEST_ASSERT_FALSE(reacts(UNDO));
    press(PLUG);
    ASSERT_ROW(PLUG, "Synchronisation…", "");
    settle();
    draw();
    TEST_ASSERT_TRUE(reacts(UNDO));
}

static void test_AFF_16_6_the_waking_gesture_does_not_open_them(void)
{
    scene_wait(LOCK_DELAY_MS);
    scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_TRUE(scene.state.screen.unlocked);
    settle();
    ASSERT_SHEET(false);
}

static void test_AFF_16_the_lock_button(void)
{
    open_sheet();
    ASSERT_ROW(LOCK, "Verrouiller l’écran", "Verrouiller");
    press(LOCK);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_SAI_04_1_undoing_gives_back_slots_choices_and_plug);
    RUN_TEST(test_SAI_04_2_actions_are_undone_from_the_last);
    RUN_TEST(test_SAI_04_8_twenty_actions_are_kept);
    RUN_TEST(test_SAI_04_3_the_screen_names_the_action);
    RUN_TEST(test_SAI_12_3_the_screen_names_the_action);
    RUN_TEST(test_SAI_04_4_the_day_of_the_action_is_shown);
    RUN_TEST(test_SAI_12_4_the_day_of_the_action_is_shown);
    RUN_TEST(test_SAI_04_4_an_hour_keeps_the_day_if_the_slot_is_chosen);
    RUN_TEST(test_SAI_12_4_an_hour_keeps_the_day_if_the_slot_is_chosen);
    RUN_TEST(test_SAI_04_5_only_deep_sleep_forgets);
    RUN_TEST(test_SAI_12_5_only_deep_sleep_forgets);
    RUN_TEST(test_SAI_04_6_nothing_to_undo_shows);
    RUN_TEST(test_SAI_12_6_nothing_to_redo_shows);
    RUN_TEST(test_SAI_12_1_redoing_gives_back_slots_choices_and_plug);
    RUN_TEST(test_SAI_12_2_actions_are_redone_from_the_last_undone);
    RUN_TEST(test_SAI_12_8_a_new_change_forgets_what_could_be_redone);
    RUN_TEST(test_SAI_04_7_only_the_named_action_is_undone);
    RUN_TEST(test_SAI_12_7_only_the_named_action_is_redone);
    RUN_TEST(test_SAI_04_7_the_band_undoes_only_the_named_action);
    RUN_TEST(test_AFF_15_1_a_plug_on_by_hand_can_be_turned_off);
    RUN_TEST(test_AFF_15_2_a_plug_off_by_hand_can_be_turned_back_on);
    RUN_TEST(test_AFF_15_3_the_controller_gives_the_same_text);
    RUN_TEST(test_AFF_15_4_a_gesture_that_follows_the_schedule_says_nothing);
    RUN_TEST(test_AFF_15_5_the_shown_day_does_not_matter);
    RUN_TEST(test_AFF_15_6_proposed_once_after_waking_up);
    RUN_TEST(test_AFF_15_6_a_problem_comes_first);
    RUN_TEST(test_AFF_15_7_the_text_follows_the_schedule);
    RUN_TEST(test_AFF_15_8_nothing_in_deep_sleep);
    RUN_TEST(test_AFF_15_9_the_schedule_stays);
    RUN_TEST(test_AFF_15_10_the_screen_shows_the_order_then_its_result);
    RUN_TEST(test_EXE_05_a_fast_double_press_gives_one_order);
    RUN_TEST(test_AFF_16_the_plug_line_says_each_problem);
    RUN_TEST(test_AFF_16_the_plug_line_says_since_when_the_plug_is_unreachable);
    RUN_TEST(test_AFF_16_1_the_everyday_screen_does_not_show_them);
    RUN_TEST(test_AFF_16_2_one_gesture_opens_and_one_closes);
    RUN_TEST(test_AFF_16_3_the_slots_and_the_week_stay_visible);
    RUN_TEST(test_AFF_16_4_opening_and_closing_changes_nothing);
    RUN_TEST(test_AFF_16_5_available_when_the_plug_is_unreachable);
    RUN_TEST(test_AFF_16_6_the_waking_gesture_does_not_open_them);
    RUN_TEST(test_AFF_16_the_lock_button);
    return UNITY_END();
}
