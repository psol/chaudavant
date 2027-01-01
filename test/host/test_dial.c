// SPDX-License-Identifier: MPL-2.0
// Le doigt sur le cadran, et son dessin. Les places viennent de specs/screen_design.md, pas du code.
#include <math.h>
#include <string.h>

#include "dial.h"
#include "random_runs.h"
#include "scenario.h"
#include "screen.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define CENTER_X 270
#define CENTER_Y 240

static uint8_t bits[PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)], other_bits[sizeof(bits)];
static page_t page = {SCREEN_WIDTH, SCREEN_HEIGHT, bits}, other = {SCREEN_WIDTH, SCREEN_HEIGHT, other_bits};
static const slot_t SLOT = {.name = "Tigre", .span = {AT(14, 0), AT(16, 0)}};
static dial_t dial;
static uint32_t ms;

// Le milieu d'une case.
typedef struct {
    int x, y;
} place_t;

static place_t at(float degrees, float radius)
{
    float angle = degrees * (float)M_PI / 180;
    return (place_t){lroundf(CENTER_X + radius * sinf(angle)), lroundf(CENTER_Y - radius * cosf(angle))};
}

static place_t hour_place(int hour)
{
    return at(hour % 12 * 30, hour < 12 ? 88 : 136);
}

static place_t minute_place(int minute)
{
    return at(minute * 6, 199);
}

static finger_t finger(place_t place)
{
    return (finger_t){place.x, place.y, ms};
}

static void press(place_t place)
{
    dial_press(&dial, finger(place));
}

static void tap(place_t place)
{
    press(place);
    ms += 80;
    dial_lift(&dial);
}

// Glisse tout droit depuis le dernier point, un point toutes les 21 ms.
static place_t last;
static void slide(place_t to, int duration)
{
    place_t from = last;
    for (int done = SCENARIO_SAMPLE_MS; done <= duration; done += SCENARIO_SAMPLE_MS) {
        ms += SCENARIO_SAMPLE_MS;
        last = (place_t){from.x + (to.x - from.x) * done / duration, from.y + (to.y - from.y) * done / duration};
        dial_move(&dial, finger(last));
    }
}

static void stay(int duration)
{
    slide(last, duration);
}

static void press_and_stay_down(place_t place)
{
    press(place);
    last = place;
}

// Comme la boucle, quand l'écran est libre.
static void show(void)
{
    dial_draw(&dial, &page, dial_aimed(&dial));
    dial_seen(&dial);
}

static void open_at(int x, int y)
{
    last = (place_t){x, y};
    dial_open(&dial, &SLOT, false, AT(14, 0), finger(last));
}

void setUp(void)
{
    ms = 1000;
    paint_clear(&page);
    open_at(CENTER_X, CENTER_Y);
    dial_lift(&dial);
    show();
}

void tearDown(void)
{
}

#define ASSERT_AIMED(hour, minute) TEST_ASSERT_EQUAL_INT(AT(hour, minute), dial_aimed(&dial))

// Taper ---------------------------------------------------------------------------------------------------

static void test_a_tap_chooses_each_number(void)
{
    for (int hour = 0; hour < 24; hour++) {
        tap(hour_place(hour));
        ASSERT_AIMED(hour, 0);
    }
    for (int minute = 0; minute < 60; minute += 5) {
        tap(minute_place(minute));
        ASSERT_AIMED(23, minute);
    }
}

static void test_the_center_sets_nothing(void)
{
    tap(at(0, 0));
    ASSERT_AIMED(14, 0);
    tap(at(90, 44));
    ASSERT_AIMED(14, 0);
    tap(at(90, 46));
    ASSERT_AIMED(3, 0);
}

static void test_the_limits_between_the_circles(void)
{
    const struct {
        float radius;
        int minute;
    } TAPS[] = {{111, AT(3, 0)}, {113, AT(15, 0)}, {159, AT(15, 0)}, {161, AT(14, 15)}, {247, AT(14, 15)}};
    for (size_t i = 0; i < sizeof(TAPS) / sizeof(TAPS[0]); i++) {
        setUp();
        tap(at(90, TAPS[i].radius));
        TEST_ASSERT_EQUAL_INT(TAPS[i].minute, dial_aimed(&dial));
    }
}

// Glisser -------------------------------------------------------------------------------------------------

// Le cadran vient de s'ouvrir, et le doigt est encore posé sur l'heure touchée.
static void open_and_stay_down(int x, int y)
{
    open_at(x, y);
    show();
}

static void test_an_hour_is_chosen_where_the_finger_slows_down(void)
{
    open_and_stay_down(CENTER_X, CENTER_Y);
    slide(hour_place(9), 150);
    ASSERT_AIMED(14, 0);
    stay(130);
    ASSERT_AIMED(9, 0);
    slide(hour_place(21), 100);
    stay(130);
    ASSERT_AIMED(21, 0);
}

static void test_a_quick_stroke_to_the_edge_changes_only_the_minutes(void)
{
    for (int minute = 0; minute < 60; minute += 5) {
        open_and_stay_down(CENTER_X, CENTER_Y);
        slide(minute_place(minute), 250);
        stay(200);
        ASSERT_AIMED(14, minute);
    }
}

static void test_the_minutes_follow_the_finger_until_it_lifts(void)
{
    press_and_stay_down(minute_place(0));
    for (int minute = 5; minute < 60; minute += 5) {
        slide(minute_place(minute), 42);
        ASSERT_AIMED(14, minute);
    }
    // Il déborde sur les heures : ce sont toujours les minutes.
    slide(at(330, 140), 200);
    stay(300);
    ASSERT_AIMED(14, 55);
}

// Un seul trait : l'heure, puis les minutes.
static void test_SAI_10_2_one_stroke_sets_the_hour_then_the_minutes(void)
{
    open_and_stay_down(CENTER_X, CENTER_Y);
    slide(minute_place(45), 200);
    ASSERT_AIMED(14, 45);
    open_and_stay_down(CENTER_X, CENTER_Y);
    slide(hour_place(9), 200);
    stay(200);
    slide(minute_place(15), 300); // À l'opposé, en repassant par le centre.
    stay(100);
    ASSERT_AIMED(9, 15);
}

// De vrais traits, enregistrés sur le M5Paper. Le cadran apparaît pendant que le doigt reste posé.
static void replay(const char *path, int minute)
{
    static sim_stroke_t stroke;
    sim_stroke_read(&stroke, path);
    uint32_t start = ms, drawn = 0;
    open_at(stroke.points[0].x, stroke.points[0].y);
    for (int i = 1; i < stroke.count; i++) {
        ms = start + stroke.points[i].ms;
        dial_move(&dial, finger((place_t){stroke.points[i].x, stroke.points[i].y}));
        if (stroke.points[i].ms >= 900 && ms - drawn >= 250) { // Comme mesuré.
            show();
            drawn = ms;
        }
    }
    dial_lift(&dial);
    TEST_ASSERT_EQUAL_INT_MESSAGE(minute, dial_aimed(&dial), path);
}

static void test_SAI_10_2_strokes_recorded_on_the_m5paper(void)
{
    replay(STROKE_DIR "/14_00_to_14_45.csv", AT(14, 45));
    replay(STROKE_DIR "/14_45_to_9_15.csv", AT(9, 15));
    replay(STROKE_DIR "/quick_to_30.csv", AT(14, 30));
}

static void test_the_finger_that_opens_must_move_first(void)
{
    // Près du bord, le cadran ne se centre pas sous lui. Il est alors posé sur un chiffre qu'il ne vise pas.
    const int PLACES[][2] = {{60, 200}, {100, 140}, {160, 110}, {400, 120}, {480, 200}, {300, 800}, {60, 690}};
    for (size_t i = 0; i < sizeof(PLACES) / sizeof(PLACES[0]); i++) {
        open_and_stay_down(PLACES[i][0], PLACES[i][1]);
        stay(500);
        slide((place_t){last.x + 15, last.y + 15}, 100);
        stay(500);
        ASSERT_AIMED(14, 0);
    }
}

// Parti du cercle des minutes, il le quitte sans rien y choisir.
static void test_the_minutes_wait_until_the_finger_crosses_the_hours(void)
{
    open_and_stay_down(60, 200); // Le centre est en 236, 236.
    TEST_ASSERT_EQUAL_FLOAT(236, dial.center.x);
    TEST_ASSERT_GREATER_THAN_FLOAT(170, hypotf(60 - dial.center.x, 200 - dial.center.y));
    slide((place_t){62, 160}, 200);
    ASSERT_AIMED(14, 0);
    slide((place_t){236 - 88, 236}, 200); // 9 h.
    stay(130);
    ASSERT_AIMED(9, 0);
}

static void test_a_shaking_finger_does_not_change_the_number(void)
{
    press_and_stay_down(at(14, 88)); // Tout près de la limite de 0 h et 1 h.
    ASSERT_AIMED(0, 0);
    slide(at(18, 88), 42);
    stay(300);
    ASSERT_AIMED(0, 0);
    slide(at(20, 88), 42);
    stay(300);
    ASSERT_AIMED(1, 0);
    press_and_stay_down(at(0, 110)); // Près du trait.
    slide(at(0, 116), 42);
    stay(300);
    ASSERT_AIMED(0, 0);
    slide(at(0, 120), 42);
    stay(300);
    ASSERT_AIMED(12, 0);
}

// Ce que garde un lever -------------------------------------------------------------------------------------

static void test_SAI_02_1_a_lift_keeps_the_last_hour_drawn(void)
{
    press_and_stay_down(minute_place(10));
    show();
    slide(minute_place(20), 100);
    dial_draw(&dial, &page, dial_aimed(&dial)); // En cours de dessin au lever.
    slide(minute_place(40), 100);
    ASSERT_AIMED(14, 40);
    dial_lift(&dial);
    ASSERT_AIMED(14, 20);
}

static void test_SAI_02_1_a_stroke_ended_before_the_dial_appears_changes_nothing(void)
{
    open_at(CENTER_X, CENTER_Y);
    slide(hour_place(9), 200);
    stay(200);
    dial_lift(&dial);
    show();
    ASSERT_AIMED(14, 0);
    // Même si son dessin a déjà commencé.
    open_at(CENTER_X, CENTER_Y);
    dial_draw(&dial, &page, dial_aimed(&dial));
    slide(hour_place(9), 200);
    stay(200);
    dial_lift(&dial);
    dial_seen(&dial);
    ASSERT_AIMED(14, 0);
}

static void test_the_first_image_shows_the_hour_before_the_gesture(void)
{
    open_at(CENTER_X, CENTER_Y);
    slide(hour_place(9), 200);
    stay(200);
    ASSERT_AIMED(14, 0);
    show();
    stay(50);
    ASSERT_AIMED(9, 0); // Le doigt y est encore.
}

// Des appuis pendant un dessin : l'heure et les minutes comptent toutes deux.
static void test_SAI_02_3_taps_add_up_while_the_screen_draws(void)
{
    tap(hour_place(9));
    tap(minute_place(15));
    ASSERT_AIMED(9, 15);
    tap(hour_place(7));
    ASSERT_AIMED(7, 15);
}

// Le glissé qui suit un appui s'oublie, l'appui reste.
static void test_a_lift_keeps_the_press_that_was_not_drawn_yet(void)
{
    press_and_stay_down(minute_place(10));
    slide(minute_place(40), 100);
    dial_lift(&dial);
    ASSERT_AIMED(14, 10);
}

// Poser le doigt avant que le cadran n'apparaisse ne choisit rien à l'aveugle.
static void test_a_press_on_an_invisible_dial_sets_nothing(void)
{
    open_at(CENTER_X, CENTER_Y);
    dial_lift(&dial);
    tap(hour_place(9));
    show();
    ASSERT_AIMED(14, 0);
}

// Le dessin --------------------------------------------------------------------------------------------------

static void test_the_center_stays_on_the_screen_under_the_finger(void)
{
    const struct {
        int x, y, center_x, center_y;
    } OPENINGS[] = {{270, 240, 270, 240}, {250, 120, 250, 236}, {20, 300, 236, 244},
                    {520, 690, 304, 700}, {300, 710, 300, 710}, {280, 790, 280, 724}};
    for (size_t i = 0; i < sizeof(OPENINGS) / sizeof(OPENINGS[0]); i++) {
        open_at(OPENINGS[i].x, OPENINGS[i].y);
        TEST_ASSERT_EQUAL_FLOAT(OPENINGS[i].center_x, dial.center.x);
        TEST_ASSERT_EQUAL_FLOAT(OPENINGS[i].center_y, dial.center.y);
    }
}

// Dessiner les seules cases changées donne la même image que tout redessiner.
static void check_partial_drawing(random_t *random)
{
    dial_t whole;
    slot_t slot = SLOT;
    strcpy(slot.name, random_chance(random, 50) ? "Réveil tardif" : "&&&&&&&&&");
    finger_t start = {random_between(random, 0, SCREEN_WIDTH - 1), random_between(random, 100, 800), 0};
    bool end = random_chance(random, 50);
    paint_clear(&page);
    dial_open(&dial, &slot, end, 0, start);
    for (int i = 0; i < 8; i++) {
        int before = dial.drawn, minute = random_between(random, 0, 287) * 5;
        TEST_ASSERT_EQUAL(minute != before, dial_draw(&dial, &page, minute));
        TEST_ASSERT_FALSE(dial_draw(&dial, &page, minute));
        paint_clear(&other);
        dial_open(&whole, &slot, end, 0, start);
        dial_draw(&whole, &other, minute);
        TEST_ASSERT_EQUAL_MEMORY(other_bits, bits, sizeof(bits));
    }
}

static void test_drawing_only_the_changes_gives_the_same_image(void)
{
    random_runs(20, check_partial_drawing);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_a_tap_chooses_each_number);
    RUN_TEST(test_the_center_sets_nothing);
    RUN_TEST(test_the_limits_between_the_circles);
    RUN_TEST(test_an_hour_is_chosen_where_the_finger_slows_down);
    RUN_TEST(test_a_quick_stroke_to_the_edge_changes_only_the_minutes);
    RUN_TEST(test_the_minutes_follow_the_finger_until_it_lifts);
    RUN_TEST(test_SAI_10_2_one_stroke_sets_the_hour_then_the_minutes);
    RUN_TEST(test_SAI_10_2_strokes_recorded_on_the_m5paper);
    RUN_TEST(test_the_finger_that_opens_must_move_first);
    RUN_TEST(test_the_minutes_wait_until_the_finger_crosses_the_hours);
    RUN_TEST(test_a_shaking_finger_does_not_change_the_number);
    RUN_TEST(test_SAI_02_1_a_lift_keeps_the_last_hour_drawn);
    RUN_TEST(test_SAI_02_1_a_stroke_ended_before_the_dial_appears_changes_nothing);
    RUN_TEST(test_the_first_image_shows_the_hour_before_the_gesture);
    RUN_TEST(test_SAI_02_3_taps_add_up_while_the_screen_draws);
    RUN_TEST(test_a_lift_keeps_the_press_that_was_not_drawn_yet);
    RUN_TEST(test_a_press_on_an_invisible_dial_sets_nothing);
    RUN_TEST(test_the_center_stays_on_the_screen_under_the_finger);
    RUN_TEST(test_drawing_only_the_changes_gives_the_same_image);
    return UNITY_END();
}
