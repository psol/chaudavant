// SPDX-License-Identifier: MPL-2.0
// Ce que l'écran et la prise répondent à un changement (AFF-17, SAI-11), un critère à la fois. Il est 12:00.
#include "app_scene.h"
#include "unity.h"

static void settle(void)
{
    scene_answer();
    scene_wait(CONFIRMATION_MS);
    TEST_ASSERT_EQUAL_INT(EXCHANGE_NONE, scene.state.exchange.phase);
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

#define ASSERT_CENTER(expected_center, expected_text) do { \
        TEST_ASSERT_EQUAL_INT(expected_center, scene_view().center); \
        TEST_ASSERT_EQUAL_INT(expected_text, scene_view().center_text); \
    } while (0)
#define ASSERT_BAND(expected) TEST_ASSERT_EQUAL_INT(expected, scene_view().band)
#define ASSERT_SYNCING() ASSERT_CENTER(CENTER_PLUG_SYNCING, CENTER_TEXT_SYNCING)

static void set_hour(bool end, int minute)
{
    scene_touch_hour(LONG, end);
    scene_turn_dial(minute);
    scene_do_type(ACTION_ELSEWHERE);
}

// La plage Long à ces heures, active aujourd'hui ou non, et déjà dans la prise.
static void start_with(int from, int to, bool active)
{
    setUp();
    set_hour(false, from);
    set_hour(true, to);
    if (active) {
        scene_touch_slot(LONG);
    }
    scene_wait(SEND_DELAY_MS);
    settle();
    TEST_ASSERT_EQUAL(active && from <= AT(12, 0) && to > AT(12, 0), scene.plug.on);
}

// AFF-17 -----------------------------------------------------------------------------------------------

static void test_AFF_17_1_every_exchange_shows(void)
{
    setUp();
    scene_wait(LOCK_DELAY_MS);
    scene_wake(ACTION_WOKEN_BY_WHEEL); // Une lecture.
    ASSERT_SYNCING();
    settle();
    scene_touch_slot(LONG); // Un envoi.
    scene_wait(SEND_DELAY_MS);
    ASSERT_SYNCING();
    settle();
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON); // Une commande manuelle.
    ASSERT_SYNCING();
    scene_fail(false);
    scene_touch_button(BUTTON_RETRY);
    ASSERT_SYNCING();
}

static void test_AFF_17_2_slots_react_during_an_exchange(void)
{
    scene_wait(LOCK_DELAY_MS);
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_TRUE(scene_view().slots_react);
    scene_touch_slot(LONG);
    set_hour(false, AT(15, 30));
    TEST_ASSERT_TRUE(slot_is_active(&scene.state.program, LONG, 0));
    TEST_ASSERT_EQUAL_INT(AT(15, 30), scene.state.program.slots[LONG].span.start);
    ASSERT_SYNCING();
}

static void test_AFF_17_3_the_screen_says_what_was_confirmed(void)
{
    const struct {
        int slot, day;
        center_text_t expected;
    } CASES[] = {{LONG, 0, CENTER_TEXT_SAVED},
                 {OBJECTIF, 0, CENTER_TEXT_PLUG_ON},
                 {OBJECTIF, 0, CENTER_TEXT_PLUG_OFF},
                 {LONG, 5, CENTER_TEXT_ANSWERS}}; // Rien à changer dans la prise.
    for (int i = 0; i < 4; i++) {
        scene_touch_day(CASES[i].day);
        scene_touch_slot(CASES[i].slot);
        TEST_ASSERT_NOT_EQUAL(CENTER_PLUG_CHECKED, scene_view().center);
        scene_wait(SEND_DELAY_MS);
        ASSERT_SYNCING(); // Jamais avant la relecture.
        scene_answer();
        ASSERT_CENTER(CENTER_PLUG_CHECKED, CASES[i].expected);
    }
}

static void test_AFF_17_3_a_failure_shows_a_problem(void)
{
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS);
    scene_fail(false);
    ASSERT_CENTER(CENTER_PROBLEM, CENTER_TEXT_NONE);
    ASSERT_BAND(BAND_UNREACHABLE);
}

static void test_AFF_17_4_modified_only_for_the_day_in_the_plug(void)
{
    scene_touch_slot(LONG);
    ASSERT_CENTER(CENTER_PLUG_WAITING, CENTER_TEXT_MODIFIED);
    scene_touch_slot(LONG); // Revenu comme avant.
    ASSERT_CENTER(CENTER_HOUR, CENTER_TEXT_NONE);
    scene_touch_day(5);
    scene_touch_slot(LONG);
    ASSERT_CENTER(CENTER_HOUR, CENTER_TEXT_NONE);
}

static void test_AFF_17_5_the_confirmation_disappears_alone(void)
{
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    scene_wait(CONFIRMATION_MS - 1);
    ASSERT_CENTER(CENTER_PLUG_CHECKED, CENTER_TEXT_SAVED);
    scene_wait(1);
    ASSERT_CENTER(CENTER_HOUR, CENTER_TEXT_NONE);
}

static void test_AFF_17_6_alone_only_a_correction_shows(void)
{
    scene_wait(LOCK_DELAY_MS);
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    ASSERT_CENTER(CENTER_LOGO, CENTER_TEXT_NONE); // Une lecture ne se voit pas.
    scene_do((action_t){.type = ACTION_CORRECTION_STARTED, .exchange.number = scene.request.number});
    ASSERT_SYNCING();
    scene_answer();
    ASSERT_CENTER(CENTER_LOGO, CENTER_TEXT_NONE);
}

// SAI-11 -----------------------------------------------------------------------------------------------

static void test_SAI_11_1_changing_the_hours_switches_the_plug(void)
{
    start_with(AT(11, 0), AT(11, 30), true);
    set_hour(true, AT(14, 0));
    ASSERT_BAND(BAND_TURNS_ON);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_TRUE(scene.plug.on);
    start_with(AT(10, 0), AT(15, 0), true);
    set_hour(false, AT(14, 0));
    ASSERT_BAND(BAND_TURNS_OFF);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_FALSE(scene.plug.on);
    // Elle se rallume à l'heure, d'après ses propres tâches.
    scene_wait(LOCK_DELAY_MS);
    while (scene.now.utc % 86400 < 13 * 3600 - 60) { // 13:59 à Paris.
        scene_wait(MINUTE_MS);
        if (scene.pending) {
            scene_answer();
        }
    }
    TEST_ASSERT_FALSE(scene.plug.on);
    scene_wait(MINUTE_MS);
    TEST_ASSERT_TRUE(scene.plug.on);
}

static void test_SAI_11_2_choosing_or_removing_a_running_slot_switches_the_plug(void)
{
    start_with(AT(10, 0), AT(16, 0), false);
    for (int on = 1; on >= 0; on--) {
        scene_touch_slot(LONG);
        ASSERT_BAND(on ? BAND_TURNS_ON : BAND_TURNS_OFF);
        scene_wait(SEND_DELAY_MS);
        scene_answer();
        TEST_ASSERT_EQUAL(on, scene.plug.on);
    }
}

static void test_SAI_11_3_the_shown_day_does_not_matter(void)
{
    start_with(AT(11, 0), AT(11, 30), true);
    scene_touch_day(3);
    set_hour(true, AT(14, 0));
    TEST_ASSERT_EQUAL_INT(3, scene_view().shown_day);
    ASSERT_BAND(BAND_TURNS_ON);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_TRUE(scene.plug.on);
    // Inactive aujourd'hui.
    start_with(AT(11, 0), AT(11, 30), false);
    set_hour(true, AT(14, 0));
    ASSERT_BAND(BAND_NONE);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_FALSE(scene.plug.on);
}

static void test_SAI_11_4_nothing_switches_if_the_planned_state_is_the_same(void)
{
    start_with(AT(10, 0), AT(15, 0), true);
    set_hour(true, AT(16, 0));
    ASSERT_BAND(BAND_NONE);
    // Éteinte au bouton, elle le reste.
    scene_press_plug_button();
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_TRUE(scene.report.sent);
    TEST_ASSERT_FALSE(scene.plug.on);
    // Une autre plage active couvre 12:00.
    start_with(AT(10, 0), AT(15, 0), true);
    scene_touch_slot(OBJECTIF);
    ASSERT_BAND(BAND_NONE);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_TRUE(scene.plug.on);
}

static void test_SAI_11_5_announced_at_once_then_confirmed(void)
{
    scene_touch_slot(OBJECTIF);
    ASSERT_BAND(BAND_TURNS_ON);
    TEST_ASSERT_EQUAL_INT(BUTTON_UNDO, scene_view().band_button);
    scene_wait(SEND_DELAY_MS);
    ASSERT_BAND(BAND_TURNS_ON); // Jusqu'à la confirmation.
    TEST_ASSERT_FALSE(scene.plug.on);
    scene_answer();
    ASSERT_BAND(BAND_NONE);
    ASSERT_CENTER(CENTER_PLUG_CHECKED, CENTER_TEXT_PLUG_ON);
}

// Remarqué à l'essai : « La prise répond » s'affichait après un changement annulé, sans raison visible.
static void test_SAI_11_5_undone_before_the_sending(void)
{
    int before = scene.exchanges;
    for (int undo = 0; undo < 2; undo++) {
        scene_touch_slot(OBJECTIF);
        if (undo) {
            scene_touch_button(BUTTON_UNDO);
        } else {
            scene_touch_slot(OBJECTIF); // Un second appui annule aussi.
        }
        ASSERT_BAND(BAND_NONE);
        ASSERT_CENTER(CENTER_HOUR, CENTER_TEXT_NONE);
        scene_wait(SEND_DELAY_MS);
        ASSERT_CENTER(CENTER_HOUR, CENTER_TEXT_NONE);
        TEST_ASSERT_EQUAL_INT(before, scene.exchanges);
    }
    // Annuler un seul changement sur deux : l'autre part.
    scene_touch_slot(LONG);
    scene_touch_slot(OBJECTIF);
    scene_touch_button(BUTTON_UNDO);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    ASSERT_CENTER(CENTER_PLUG_CHECKED, CENTER_TEXT_SAVED);
    TEST_ASSERT_FALSE(scene.plug.on);
}

static void test_SAI_11_6_undoing_switches_the_plug_back(void)
{
    scene_touch_slot(OBJECTIF);
    scene_wait(SEND_DELAY_MS);
    settle();
    TEST_ASSERT_TRUE(scene.plug.on);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_TURNS_OFF, scene_view().plug_line);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_FALSE(scene.plug.on);
}

// « Annuler » pendant l'envoi : la prise reçoit le premier changement, puis son annulation.
static void test_SAI_11_6_undoing_during_the_sending(void)
{
    scene_touch_slot(OBJECTIF);
    scene_wait(SEND_DELAY_MS);
    scene_touch_button(BUTTON_UNDO);
    scene_answer();
    TEST_ASSERT_TRUE(scene.plug.on);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_FALSE(scene.plug.on);
}

// La prise ne répond pas à 12:00. Elle reçoit le changement plus tard, et c'est cette heure-là qui compte.
static void test_SAI_11_7_the_hour_of_the_sending_counts(void)
{
    const int SLOTS[] = {OBJECTIF, LONG}; // 11:30–14:00, puis 15:00–16:00.
    for (int i = 0; i < 2; i++) {
        setUp();
        scene_touch_slot(SLOTS[i]);
        ASSERT_BAND(i ? BAND_NONE : BAND_TURNS_ON);
        scene_wait(SEND_DELAY_MS);
        scene_fail(false);
        scene_wait(LOCK_DELAY_MS);
        scene_shift_clock(3 * 3600 + 10 * 60);
        scene_wake(ACTION_WOKEN_BY_CLOCK);
        scene_answer();
        TEST_ASSERT_EQUAL(i == 1, scene.plug.on);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_AFF_17_1_every_exchange_shows);
    RUN_TEST(test_AFF_17_2_slots_react_during_an_exchange);
    RUN_TEST(test_AFF_17_3_the_screen_says_what_was_confirmed);
    RUN_TEST(test_AFF_17_3_a_failure_shows_a_problem);
    RUN_TEST(test_AFF_17_4_modified_only_for_the_day_in_the_plug);
    RUN_TEST(test_AFF_17_5_the_confirmation_disappears_alone);
    RUN_TEST(test_AFF_17_6_alone_only_a_correction_shows);
    RUN_TEST(test_SAI_11_1_changing_the_hours_switches_the_plug);
    RUN_TEST(test_SAI_11_2_choosing_or_removing_a_running_slot_switches_the_plug);
    RUN_TEST(test_SAI_11_3_the_shown_day_does_not_matter);
    RUN_TEST(test_SAI_11_4_nothing_switches_if_the_planned_state_is_the_same);
    RUN_TEST(test_SAI_11_5_announced_at_once_then_confirmed);
    RUN_TEST(test_SAI_11_5_undone_before_the_sending);
    RUN_TEST(test_SAI_11_6_undoing_switches_the_plug_back);
    RUN_TEST(test_SAI_11_6_undoing_during_the_sending);
    RUN_TEST(test_SAI_11_7_the_hour_of_the_sending_counts);
    return UNITY_END();
}
