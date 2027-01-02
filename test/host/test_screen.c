// SPDX-License-Identifier: MPL-2.0
// L'écran du jour : ce qu'il montre, où il réagit, et ses écrans de référence.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "dial.h"
#include "local_time.h"
#include "reference.h"
#include "screen.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define WEDNESDAY 20831 // Le 13 janvier 2027.
#define RING_X 270
#define RING_Y 440

static uint8_t bits[PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)], other_bits[sizeof(bits)];
static page_t page = {SCREEN_WIDTH, SCREEN_HEIGHT, bits};
static targets_t targets;
static view_t view;

void setUp(void)
{
    view = (view_t){.unlocked = true, .center = CENTER_HOUR, .minute = AT(7, 30), .slots_react = true, .charge = 80};
    view.program.today = WEDNESDAY;
}

void tearDown(void)
{
}

static const char *const FIVE_NAMES[SLOT_MAX] = {"Objectif", "Glacier", "Musique", "Lucarne", "Annuel"};

static void add(const char *name, int start, int end, bool active)
{
    int slot = view.program.count;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_add(&view.program, name, (span_t){start, end}));
    slot_set_active(&view.program, slot, view.shown_day, active);
}

static void draw(void)
{
    slot_order(&view.program, view.order);
    screen_draw(&view, &page, &targets);
}

static bool changes_when_drawn_again(void)
{
    memcpy(other_bits, bits, sizeof(bits));
    draw();
    return memcmp(other_bits, bits, sizeof(bits));
}

static void check_page(const char *name, reference_kind_t kind)
{
    image_t image = image_create(SCREEN_WIDTH, SCREEN_HEIGHT);
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            image_set(&image, x, y, paint_is_black(&page, x, y) ? IMAGE_BLACK : IMAGE_WHITE);
        }
    }
    reference_check(&image, name, kind);
    image_free(&image);
}

static void check(const char *name, reference_kind_t kind)
{
    draw();
    check_page(name, kind);
}

// Une semaine ordinaire, à quatre plages.
static void fill_week(void)
{
    add("Tigre", AT(7, 0), AT(7, 45), true);
    add("Glacier", AT(8, 30), AT(9, 15), false);
    add("Objectif", AT(17, 0), AT(19, 0), true);
    add("Long", AT(20, 0), AT(22, 30), false);
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(&view.program, day % 4, day, true);
    }
}

// Écrans de référence --------------------------------------------------------------------------------

static void test_AFF_02_references(void)
{
    fill_week();
    check("day_awake", REFERENCE_PLAIN);
    view.shown_day = 1;
    check("day_tomorrow", REFERENCE_PLAIN);
    view.shown_day = 3;
    check("day_saturday", REFERENCE_PLAIN);
    view.shown_day = 0;
    view.unlocked = view.slots_react = false;
    view.center = CENTER_LOGO;
    view.charge = 35;
    check("day_locked", REFERENCE_WITH_LOGO);
}

static void test_reference_new_controller(void)
{
    view.program = program_new();
    view.program.today = WEDNESDAY;
    check("new_controller", REFERENCE_PLAIN);
}

static void test_reference_two_slots(void)
{
    add("Tigre", AT(7, 0), AT(7, 45), true);
    add("Objectif", AT(17, 0), AT(19, 0), true);
    check("slots_2", REFERENCE_PLAIN);
}

static void test_reference_three_slots(void)
{
    add("Tigre", AT(7, 0), AT(7, 45), true);
    add("Glacier", AT(8, 30), AT(9, 15), true);
    add("Objectif", AT(17, 0), AT(19, 0), true);
    check("slots_3", REFERENCE_PLAIN);
}

static void test_reference_five_slots_that_overlap(void)
{
    add("Tigre", AT(7, 0), AT(7, 45), true);
    add("Glacier", AT(7, 30), AT(9, 15), false);
    add("Long", AT(9, 0), AT(10, 30), true);
    add("Musique", AT(14, 0), AT(18, 0), true);
    add("Balai", AT(15, 0), AT(16, 0), true);
    check("slots_5_overlap", REFERENCE_PLAIN);
}

static void test_reference_three_slots_across_noon(void)
{
    add("Tigre", AT(8, 0), AT(9, 0), false);
    add("Glacier", AT(10, 0), AT(13, 0), true);
    add("Objectif", AT(10, 30), AT(14, 0), false);
    add("Long", AT(11, 0), AT(15, 0), true);
    check("slots_noon", REFERENCE_PLAIN);
}

static void test_reference_slots_at_midnight(void)
{
    add("Tigre", AT(0, 0), AT(1, 0), true);
    add("Glacier", AT(8, 0), AT(9, 0), false);
    add("Objectif", AT(13, 0), AT(14, 0), true);
    add("Long", AT(23, 0), AT(24, 0), true);
    check("slots_midnight", REFERENCE_PLAIN);
}

static void test_reference_midnight_beside_noon(void)
{
    add("Tigre", AT(0, 0), AT(1, 0), true);
    add("Glacier", AT(11, 0), AT(13, 0), true);
    add("Long", AT(23, 0), AT(24, 0), false);
    check("slots_midnight_noon", REFERENCE_PLAIN);
}

static void check_center(const char *name, center_t center, center_text_t text)
{
    view.center = center;
    view.center_text = text;
    check(name, REFERENCE_PLAIN);
}

static void test_reference_confirmation(void)
{
    fill_week();
    check_center("plug_modified", CENTER_PLUG_WAITING, CENTER_TEXT_MODIFIED);
    check_center("plug_syncing", CENTER_PLUG_SYNCING, CENTER_TEXT_SYNCING);
    check_center("plug_saved", CENTER_PLUG_CHECKED, CENTER_TEXT_SAVED);
    check_center("plug_answers", CENTER_PLUG_CHECKED, CENTER_TEXT_ANSWERS);
    check_center("plug_on", CENTER_PLUG_CHECKED, CENTER_TEXT_PLUG_ON);
    check_center("plug_off", CENTER_PLUG_CHECKED, CENTER_TEXT_PLUG_OFF);
}

static void test_reference_immediate_effect(void)
{
    fill_week();
    view.band_button = BUTTON_UNDO;
    view.band = BAND_TURNS_ON;
    check_center("band_turns_on", CENTER_PLUG_WAITING, CENTER_TEXT_MODIFIED);
    view.band = BAND_TURNS_OFF;
    check("band_turns_off", REFERENCE_PLAIN);
}

static void check_sheet(const char *name, plug_line_t line, button_t button)
{
    view.plug_line = line;
    view.plug_button = button;
    check(name, REFERENCE_PLAIN);
}

static change_t chosen(int slot, int day, bool active)
{
    return (change_t){.kind = CHANGE_ACTIVE, .slot = slot, .day = day, .active = active};
}

// Une image par texte de la ligne de la prise. Les autres lignes changent en chemin.
static void test_AFF_16_references(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    fill_week();
    view.control = CONTROL_SHEET;
    check_sheet("sheet_empty", PLUG_LINE_OFF, BUTTON_TURN_ON);
    view.undo = chosen(2, 2, true);
    view.can_undo = true;
    view.shown_day = 2;
    check_sheet("sheet_changes", PLUG_LINE_ON, BUTTON_TURN_OFF);
    view.redo = (change_t){.kind = CHANGE_SPAN, .slot = 0, .after = {AT(7, 0), AT(7, 45)}};
    view.can_redo = true;
    check_sheet("sheet_undone", PLUG_LINE_TURNS_ON, BUTTON_NONE);
    check_sheet("sheet_off_by_hand", PLUG_LINE_OFF_BY_HAND, BUTTON_TURN_BACK_ON);
    slot_set_active(&view.program, 0, 0, false);
    view.undo = chosen(0, 0, false);
    view.shown_day = 0;
    check_sheet("sheet_turns_off", PLUG_LINE_TURNS_OFF, BUTTON_NONE);
    check_sheet("sheet_on_by_hand", PLUG_LINE_ON_BY_HAND, BUTTON_TURN_OFF);
    view.center = CENTER_PLUG_SYNCING;
    view.center_text = CENTER_TEXT_SYNCING;
    check_sheet("sheet_syncing", PLUG_LINE_SYNCING, BUTTON_NONE);
    view.center = CENTER_PROBLEM;
    view.center_text = CENTER_TEXT_NONE;
    view.can_undo = view.can_redo = false;
    view.since = utc_from_local(WEDNESDAY - 1, AT(20, 30) * 60);
    check_sheet("sheet_unreachable_yesterday", PLUG_LINE_UNREACHABLE, BUTTON_RETRY);
    view.minute = AT(21, 15);
    view.since = utc_from_local(WEDNESDAY, AT(20, 30) * 60);
    check_sheet("sheet_unreachable", PLUG_LINE_UNREACHABLE, BUTTON_RETRY);
}

// Comme la boucle principale : l'écran du jour, puis le cadran par-dessus. Le doigt a touché cette heure en x, y.
static void check_dial(const char *name, int slot, bool end, int minute, int x, int y)
{
    dial_t dial;
    view.control = CONTROL_DIAL;
    view.center = CENTER_NOTHING;
    draw();
    TEST_ASSERT_EQUAL_INT(ACTION_HOUR, screen_action_at(&targets, x, y).type);
    TEST_ASSERT_EQUAL_INT(slot, screen_action_at(&targets, x, y).slot);
    TEST_ASSERT_EQUAL(end, screen_action_at(&targets, x, y).end);
    dial_open(&dial, &view.program.slots[slot], end, minute, (finger_t){x, y, 0});
    dial_draw(&dial, &page, minute);
    check_page(name, REFERENCE_PLAIN);
}

static void test_reference_dial(void)
{
    fill_week();
    check_dial("dial_start", 0, false, AT(7, 0), 130, 135);
    check_dial("dial_end_below", 2, true, AT(19, 0), 200, 745);
}

static void test_reference_dial_with_a_long_name(void)
{
    add("Tigre", AT(7, 0), AT(7, 45), true);
    add("Réveil tardif", AT(8, 0), AT(9, 30), true);
    add("Long", AT(9, 0), AT(10, 30), false);
    add("Musique", AT(14, 0), AT(18, 0), true);
    add("Balai", AT(23, 0), AT(24, 0), true);
    check_dial("dial_long_name", 1, false, AT(8, 0), 235, 95);
    check_dial("dial_midnight", 4, true, 0, 390, 765); // 24:00 se lit 0 h.
}

// Ce que montre l'écran ------------------------------------------------------------------------------

// Les points 1 à 4 : chaque information se voit, donc la changer change l'image. Le point 5 est dans le ticket #38.
static void test_AFF_02_each_piece_of_information_shows(void)
{
    fill_week();
    draw();
    TEST_ASSERT_FALSE(changes_when_drawn_again());
    view.shown_day = 1;
    TEST_ASSERT_TRUE(changes_when_drawn_again());
    slot_set_active(&view.program, 3, view.shown_day, true); // Autour de l'anneau et dedans.
    TEST_ASSERT_TRUE(changes_when_drawn_again());
    slot_set_active(&view.program, 1, 6, true); // Dans le semainier seulement.
    TEST_ASSERT_TRUE(changes_when_drawn_again());
    slot_set_span(&view.program, 3, (span_t){AT(20, 0), AT(22, 35)});
    TEST_ASSERT_TRUE(changes_when_drawn_again());
    view.minute++;
    TEST_ASSERT_TRUE(changes_when_drawn_again());
    view.charge = 20;
    TEST_ASSERT_TRUE(changes_when_drawn_again());
}

// L'anneau -------------------------------------------------------------------------------------------

static bool ring_is_black(float minute, float radius)
{
    float angle = minute * 2 * (float)M_PI / 720;
    return paint_is_black(&page, lroundf(RING_X + radius * sinf(angle)), lroundf(RING_Y - radius * cosf(angle)));
}

static void test_AFF_10_2_two_slots_of_45_minutes_are_apart(void)
{
    for (int half = 0; half < DAY_END; half += DAY_END / 2) {
        for (int active = 0; active < 2; active++) {
            setUp();
            add("Tigre", half + AT(7, 0), half + AT(7, 45), active);
            add("Glacier", half + AT(8, 30), half + AT(9, 15), active);
            draw();
            float radius = half ? 219 : 172;
            // Aucun point noir entre les deux, et chacune a ses bords.
            for (float minute = AT(7, 47); minute < AT(8, 28); minute += 0.5f) {
                TEST_ASSERT_FALSE(ring_is_black(minute, radius));
            }
            TEST_ASSERT_TRUE(ring_is_black(AT(7, 0) + 1, radius));
            TEST_ASSERT_TRUE(ring_is_black(AT(7, 45) - 1, radius));
            TEST_ASSERT_TRUE(ring_is_black(AT(8, 30) + 1, radius));
            TEST_ASSERT_TRUE(ring_is_black(AT(9, 15) - 1, radius));
            TEST_ASSERT_EQUAL(active, ring_is_black(AT(7, 22), radius));
        }
    }
}

// Les pixels noirs de la plage, sans le trait de l'anneau ni les chiffres.
static int slot_area(int start)
{
    setUp();
    add("Tigre", start, start + 60, true);
    add("Loin", (start + 360) % DAY_END, (start + 360) % DAY_END + 15, false);
    draw();
    int area = 0;
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            float dx = x - RING_X, dy = y - RING_Y, radius = hypotf(dx, dy);
            float minute = fmodf(atan2f(dx, -dy) * 360 / (float)M_PI + 720, 720);
            bool inside = start < DAY_END / 2 ? radius > 150 && radius < 194 : radius > 202 && radius < 237;
            area += inside && minute >= start % 720 && minute <= start % 720 + 60 && paint_is_black(&page, x, y);
        }
    }
    return area;
}

static void test_AFF_10_3_one_hour_has_the_same_area_morning_and_afternoon(void)
{
    for (int hour = 0; hour < 12; hour++) {
        int morning = slot_area(hour * 60), afternoon = slot_area(hour * 60 + DAY_END / 2);
        TEST_ASSERT_GREATER_THAN_INT(2500, morning);
        TEST_ASSERT_INT_WITHIN(morning / 20, morning, afternoon);
    }
}

static void test_AFF_10_4_a_slot_across_noon_is_one_piece(void)
{
    for (int active = 0; active < 2; active++) {
        setUp();
        add("Tigre", AT(11, 0), AT(13, 0), active);
        add("Glacier", AT(18, 0), AT(19, 0), false);
        draw();
        // Du milieu de la partie du matin à celui de la partie de l'après-midi, en passant par midi : une seule couleur.
        for (float minute = AT(11, 30); minute <= AT(12, 0); minute++) {
            TEST_ASSERT_EQUAL(active, ring_is_black(minute, 172));
        }
        for (float radius = 172; radius <= 219; radius++) {
            TEST_ASSERT_EQUAL(active, ring_is_black(0, radius));
        }
        for (float minute = 0; minute <= 30; minute++) {
            TEST_ASSERT_EQUAL(active, ring_is_black(minute, 219));
        }
    }
}

static void test_midnight_and_noon_stay_two_slots(void)
{
    for (int crosses = 0; crosses < 2; crosses++) {
        setUp();
        add("Tigre", AT(0, 0), AT(1, 0), true);
        add("Glacier", AT(11, 0), crosses ? AT(13, 0) : AT(12, 0), true);
        if (!crosses) {
            add("Long", AT(12, 0), AT(12, 30), true);
        }
        add("Balai", AT(23, 0), AT(24, 0), true);
        draw();
        TEST_ASSERT_TRUE(ring_is_black(-3, 172));
        TEST_ASSERT_FALSE(ring_is_black(7, 172));
        TEST_ASSERT_TRUE(ring_is_black(13, 172));
        TEST_ASSERT_TRUE(ring_is_black(3, 219));
        TEST_ASSERT_FALSE(ring_is_black(-7, 219));
        TEST_ASSERT_TRUE(ring_is_black(-13, 219));
    }
    // Sans plage à midi, celle de minuit garde toute sa longueur.
    setUp();
    add("Tigre", AT(0, 0), AT(1, 0), true);
    add("Long", AT(20, 0), AT(21, 0), true);
    draw();
    TEST_ASSERT_TRUE(ring_is_black(2, 172));
}

static void test_choosing_a_slot_moves_nothing_else(void)
{
    add("Tigre", AT(7, 0), AT(8, 0), false);
    add("Glacier", AT(7, 30), AT(9, 0), true);
    add("Long", AT(20, 0), AT(21, 0), false);
    draw();
    bool before = ring_is_black(AT(8, 30), 160);
    for (int i = 0; i < 2; i++) {
        slot_set_active(&view.program, i ? 2 : 0, 0, true);
        draw();
        TEST_ASSERT_EQUAL(before, ring_is_black(AT(8, 30), 160));
    }
}

// Les zones à toucher --------------------------------------------------------------------------------

static point_t middle(const target_t *target)
{
    if (!target->is_sector) {
        return (point_t){target->rect.x + target->rect.w / 2, target->rect.y + target->rect.h / 2};
    }
    float angle = (target->sector.from + target->sector.to) / 2, radius = (target->sector.inner + target->sector.outer) / 2;
    return (point_t){target->center.x + radius * sinf(angle), target->center.y - radius * cosf(angle)};
}

// Chaque plage, chaque heure affichée et chaque jour ont leur zone, et aucune n'en cache une autre, quel que soit le nombre de plages.
static void test_every_slot_and_day_can_be_touched(void)
{
    for (int count = SLOT_COUNT_MIN; count <= SLOT_MAX; count++) {
        setUp();
        for (int i = 0; i < count; i++) {
            add(FIVE_NAMES[i], AT(8 + i, 0), AT(9 + i, 0), i % 2);
        }
        draw();
        int slots = 0, hours = 0, days = 0;
        for (int i = 0; i < targets.count; i++) {
            const target_t *target = &targets.targets[i];
            point_t point = middle(target);
            TEST_ASSERT_TRUE(point.x >= 0 && point.x < SCREEN_WIDTH && point.y >= 0 && point.y < SCREEN_HEIGHT);
            action_t action = screen_action_at(&targets, lroundf(point.x), lroundf(point.y));
            TEST_ASSERT_EQUAL_INT(target->action.type, action.type);
            if (action.type == ACTION_SLOT) {
                TEST_ASSERT_EQUAL_INT(target->action.slot, action.slot);
                slots |= 1 << action.slot;
            } else if (action.type == ACTION_HOUR) {
                TEST_ASSERT_EQUAL_INT(target->action.slot, action.slot);
                TEST_ASSERT_EQUAL(target->action.end, action.end);
                hours |= 1 << (2 * action.slot + action.end);
            } else {
                TEST_ASSERT_EQUAL_INT(ACTION_DAY, action.type);
                TEST_ASSERT_EQUAL_INT(target->action.day, action.day);
                days |= 1 << action.day;
            }
        }
        TEST_ASSERT_EQUAL_INT((1 << count) - 1, slots);
        TEST_ASSERT_EQUAL_INT(0xccc & ((1 << 2 * count) - 1), hours); // Les plages choisies seulement.
        TEST_ASSERT_EQUAL_INT((1 << DAY_COUNT) - 1, days);
    }
}

// Le cadran est par-dessus : ce qu'il cache ne réagit plus, ce qu'on voit autour réagit encore.
static void test_the_last_zone_added_is_on_top(void)
{
    fill_week();
    draw();
    TEST_ASSERT_EQUAL_INT(ACTION_SLOT, screen_action_at(&targets, 180, 170).type);
    targets_add_sector(&targets, (point_t){236, 236}, dial_area(), (action_t){.type = ACTION_DIAL});
    TEST_ASSERT_EQUAL_INT(ACTION_DIAL, screen_action_at(&targets, 180, 170).type);
    TEST_ASSERT_EQUAL_INT(ACTION_DIAL, screen_action_at(&targets, 236, 236 + 247).type);
    TEST_ASSERT_EQUAL_INT(ACTION_ELSEWHERE, screen_action_at(&targets, 236, 236 + 249).type);
    TEST_ASSERT_EQUAL_INT(ACTION_DAY, screen_action_at(&targets, 54, 864).type);
}

static void test_elsewhere_does_not_touch_a_zone(void)
{
    fill_week();
    draw();
    int points[][2] = {{RING_X, RING_Y}, {RING_X, RING_Y - 198}, {RING_X, 30}, {100, 40}, {510, 30}, {270, 815}};
    for (size_t i = 0; i < sizeof(points) / sizeof(points[0]); i++) {
        TEST_ASSERT_EQUAL_INT(ACTION_ELSEWHERE, screen_action_at(&targets, points[i][0], points[i][1]).type);
    }
}

// Essai sur le M5Paper : l'appui tombe souvent entre le nom et l'anneau. L'anneau, lui, ne réagit pas.
static void test_a_name_reacts_down_to_the_ring(void)
{
    fill_week();
    draw();
    for (int below = 0; below < 2; below++) {
        int side = below ? 1 : -1;
        TEST_ASSERT_EQUAL_INT(ACTION_SLOT, screen_action_at(&targets, RING_X + 80, RING_Y + side * 230).type);
        TEST_ASSERT_EQUAL_INT(ACTION_ELSEWHERE, screen_action_at(&targets, RING_X + 76, RING_Y + side * 218).type);
    }
}

static void test_a_touch_just_beside_a_day_counts(void)
{
    draw();
    TEST_ASSERT_EQUAL_INT(ACTION_DAY, screen_action_at(&targets, 54, 834 - 5).type);
    TEST_ASSERT_EQUAL_INT(ACTION_ELSEWHERE, screen_action_at(&targets, 54, 834 - 12).type);
}

// Le bandeau cache les jours : il ne les touche jamais. Cinq plages choisies donnent le plus grand nombre de zones.
static void test_the_band_hides_the_days(void)
{
    for (int i = 0; i < SLOT_MAX; i++) {
        add(FIVE_NAMES[i], AT(8 + i, 0), AT(9 + i, 0), true);
    }
    view.band = BAND_TURNS_ON;
    view.band_button = BUTTON_UNDO;
    draw();
    for (int y = 864; y < SCREEN_HEIGHT; y += 5) {
        for (int x = 0; x < SCREEN_WIDTH; x += 5) {
            action_t action = screen_action_at(&targets, x, y);
            TEST_ASSERT_EQUAL_INT(x < 390 ? ACTION_ELSEWHERE : ACTION_BUTTON, action.type);
            TEST_ASSERT_EQUAL_INT(x < 390 ? BUTTON_NONE : BUTTON_UNDO, action.button);
        }
    }
    TEST_ASSERT_EQUAL_INT(ACTION_DAY, screen_action_at(&targets, 54, 850).type); // Juste au-dessus.
    view.band_button = BUTTON_NONE;
    draw();
    TEST_ASSERT_EQUAL_INT(ACTION_ELSEWHERE, screen_action_at(&targets, 500, 910).type);
}

// Décidé avec le mainteneur : une seule limite, et le nom est refusé au-delà.
static void test_a_name_too_wide_is_refused(void)
{
    const char *fit[] = {"Après-midi", "Télétravail", "Musique", "Long"};
    const char *refused[] = {"Bibliothèque", "Entraînement", "Rendez-vous", "Petit déjeuner", "寝る"};
    for (size_t i = 0; i < sizeof(fit) / sizeof(fit[0]); i++) {
        TEST_ASSERT_TRUE_MESSAGE(screen_name_fits(fit[i]), fit[i]);
    }
    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        TEST_ASSERT_FALSE_MESSAGE(screen_name_fits(refused[i]), refused[i]);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_name_too_wide_is_refused);
    RUN_TEST(test_AFF_02_references);
    RUN_TEST(test_reference_new_controller);
    RUN_TEST(test_reference_two_slots);
    RUN_TEST(test_reference_three_slots);
    RUN_TEST(test_reference_five_slots_that_overlap);
    RUN_TEST(test_reference_three_slots_across_noon);
    RUN_TEST(test_reference_slots_at_midnight);
    RUN_TEST(test_reference_midnight_beside_noon);
    RUN_TEST(test_reference_confirmation);
    RUN_TEST(test_reference_immediate_effect);
    RUN_TEST(test_AFF_16_references);
    RUN_TEST(test_reference_dial);
    RUN_TEST(test_reference_dial_with_a_long_name);
    RUN_TEST(test_AFF_02_each_piece_of_information_shows);
    RUN_TEST(test_AFF_10_2_two_slots_of_45_minutes_are_apart);
    RUN_TEST(test_AFF_10_3_one_hour_has_the_same_area_morning_and_afternoon);
    RUN_TEST(test_AFF_10_4_a_slot_across_noon_is_one_piece);
    RUN_TEST(test_midnight_and_noon_stay_two_slots);
    RUN_TEST(test_choosing_a_slot_moves_nothing_else);
    RUN_TEST(test_every_slot_and_day_can_be_touched);
    RUN_TEST(test_the_last_zone_added_is_on_top);
    RUN_TEST(test_elsewhere_does_not_touch_a_zone);
    RUN_TEST(test_a_name_reacts_down_to_the_ring);
    RUN_TEST(test_a_touch_just_beside_a_day_counts);
    RUN_TEST(test_the_band_hides_the_days);
    return UNITY_END();
}
