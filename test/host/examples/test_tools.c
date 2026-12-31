// SPDX-License-Identifier: MPL-2.0
//
// Un exemple de chaque outil, qui le vérifie en même temps.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "random_runs.h"
#include "reference.h"
#include "scenario.h"
#include "sim_clock.h"
#include "sim_screen.h"
#include "unity.h"

static sim_clock_t sim_time;
static sim_screen_t screen;
static scenario_t scenario;

void setUp(void)
{
    sim_clock_init(&sim_time, sim_paris_ms(2027, 1, 4, 20, 0, 0));
    sim_screen_init(&screen, &sim_time, 60, 40);
    scenario_init(&scenario, &sim_time);
}

void tearDown(void)
{
    sim_screen_free(&screen);
}

// Temps simulé --------------------------------------------------------------------------------------

static void test_clock_stops_around_a_deadline(void)
{
    int64_t midnight = sim_paris_ms(2027, 1, 5, 0, 0, 0);
    sim_clock_just_before(&sim_time, midnight);
    TEST_ASSERT_EQUAL_INT(4, sim_paris_date(sim_clock_ms(&sim_time)).day);
    sim_clock_just_after(&sim_time, midnight);
    TEST_ASSERT_EQUAL_INT(5, sim_paris_date(sim_clock_ms(&sim_time)).day);
    sim_clock_advance(&sim_time, 30 * SIM_DAY_MS);
    TEST_ASSERT_EQUAL_INT64(sim_paris_ms(2027, 2, 4, 0, 0, 0), sim_clock_ms(&sim_time));
}

static void test_paris_time_changes(void)
{
    int64_t summer = INT64_C(1806195600), winter = INT64_C(1824944400);  // Valeurs de trials/plug_schedule.
    TEST_ASSERT_EQUAL_INT64(summer, sim_paris_summer_start_s(2027));
    TEST_ASSERT_EQUAL_INT64(winter, sim_paris_winter_start_s(2027));
    TEST_ASSERT_EQUAL_INT(1, sim_paris_date(summer * 1000 - 1).hour);
    TEST_ASSERT_EQUAL_INT(3, sim_paris_date(summer * 1000).hour);
    TEST_ASSERT_EQUAL_INT(2, sim_paris_date(winter * 1000).hour);
    // 2:30 n'existe pas en mars. En octobre, la première est celle d'été.
    TEST_ASSERT_EQUAL_INT64(sim_paris_ms(2027, 3, 28, 3, 30, 0), sim_paris_ms(2027, 3, 28, 2, 30, 0));
    TEST_ASSERT_EQUAL_INT64((winter - 1800) * 1000, sim_paris_ms(2027, 10, 31, 2, 30, 0));
}

// Chaque heure de 30 ans, dans les deux sens.
static void test_paris_time_round_trip(void)
{
    for (int64_t s = INT64_C(1767222000); s < INT64_C(1767222000) + 30 * INT64_C(366) * 86400; s += 3600) {
        sim_date_t date = sim_paris_date(s * 1000);
        int64_t back = sim_paris_ms(date.year, date.month, date.day, date.hour, date.minute, date.second) / 1000;
        // La seconde 2:00 du dernier dimanche d'octobre redonne la première.
        TEST_ASSERT_TRUE(back == s || (back == s - 3600 && s == sim_paris_winter_start_s(date.year)));
    }
}

// Suites au hasard ------------------------------------------------------------------------------------

static void one_draw(random_t *random)
{
    int value = random_between(random, -3, 3);
    TEST_ASSERT_TRUE(value >= -3 && value <= 3);
}

static void test_random_runs(void)
{
    random_runs(1000, one_draw);
}

static void test_same_seed_gives_the_same_draw(void)
{
    random_t a, b;
    random_init(&a, 7);
    random_init(&b, 7);
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_EQUAL_INT(random_between(&a, 0, 1000000), random_between(&b, 0, 1000000));
    }
}

// Comparaison d'images -----------------------------------------------------------------------------------

static image_t draw_sample(void)
{
    image_t image = image_create(120, 80);
    for (int x = 20; x < 100; x++) {
        for (int y = 30; y < 50; y++) {
            image_set(&image, x, y, IMAGE_BLACK);
        }
    }
    return image;
}

static void test_reference_matches(void)
{
    image_t image = draw_sample();
    reference_check(&image, "example_bar", REFERENCE_PLAIN);
    image_free(&image);
}

// Un seul pixel changé se voit, et les trois images sont écrites.
static void test_one_changed_pixel_is_found(void)
{
    image_t image = draw_sample();
    image_set(&image, 60, 40, IMAGE_WHITE);
    difference_t difference =
        reference_compare(&image, REFERENCE_DIR "/example_bar.png", WORK_DIR, "one_pixel", REFERENCE_PLAIN);
    TEST_ASSERT_TRUE(difference.has_reference);
    TEST_ASSERT_EQUAL_INT(1, difference.count);
    TEST_ASSERT_EQUAL_INT(60, difference.left);
    TEST_ASSERT_EQUAL_INT(40, difference.bottom);
    image_t actual = image_read(WORK_DIR "/one_pixel-actual.png");
    image_t shown = image_read(WORK_DIR "/one_pixel-difference.png");
    TEST_ASSERT_TRUE(image_equal(&image, &actual));
    TEST_ASSERT_EQUAL_INT(120, shown.width);
    image_free(&actual);
    image_free(&shown);
    image_free(&image);
}

static void test_missing_reference_is_found(void)
{
    image_t image = draw_sample();
    difference_t difference = reference_compare(&image, WORK_DIR "/nothing.png", WORK_DIR, "missing", REFERENCE_PLAIN);
    TEST_ASSERT_FALSE(difference.has_reference);
    TEST_ASSERT_FALSE(difference.same_size);
    image_free(&image);
}

// assets/logo/AGENTS.md : une image qui montre le chat porte la mention.
static void test_logo_notice_is_in_the_file(void)
{
    static char bytes[4096];
    image_t image = draw_sample();
    TEST_ASSERT_TRUE(reference_write(&image, WORK_DIR "/logo_notice.png", REFERENCE_WITH_LOGO));
    image_t back = image_read(WORK_DIR "/logo_notice.png");
    TEST_ASSERT_TRUE(image_equal(&image, &back));
    FILE *file = fopen(WORK_DIR "/logo_notice.png", "rb");
    TEST_ASSERT_NOT_NULL(file);
    size_t size = fread(bytes, 1, sizeof(bytes), file);
    fclose(file);
    bool found = false;
    static const char NOTICE[] = "chaudavant logo. Not covered by the MPL";
    for (size_t i = 0; i + sizeof(NOTICE) <= size; i++) {
        found = found || memcmp(bytes + i, NOTICE, sizeof(NOTICE) - 1) == 0;
    }
    TEST_ASSERT_TRUE(found);
    image_free(&back);
    image_free(&image);
}

// Écran simulé -------------------------------------------------------------------------------------------

static uint8_t black(int x, int y, const void *context)
{
    (void)x;
    (void)y;
    (void)context;
    return IMAGE_BLACK;
}

static void test_screen_shows_a_drawing_only_at_its_end(void)
{
    sim_area_t area = {10, 10, 20, 20};
    screen.draw_ms = 3000;
    sim_screen_load(&screen, area, black, NULL);
    sim_screen_start(&screen, area);
    sim_clock_advance(&sim_time, 2999);
    TEST_ASSERT_FALSE(sim_screen_is_idle(&screen));
    TEST_ASSERT_EQUAL_UINT8(IMAGE_WHITE, image_get(&screen.shown, 15, 15));
    sim_screen_wait_idle(&screen);
    TEST_ASSERT_EQUAL_INT64(3000000, sim_clock_us(&sim_time));
    TEST_ASSERT_EQUAL_UINT8(IMAGE_BLACK, image_get(&screen.shown, 15, 15));
    TEST_ASSERT_EQUAL_UINT8(IMAGE_WHITE, image_get(&screen.shown, 9, 15));
}

static void test_screen_counts_overlapping_drawings(void)
{
    sim_screen_start(&screen, (sim_area_t){0, 0, 20, 20});
    sim_screen_start(&screen, (sim_area_t){20, 0, 20, 20});
    TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
    sim_screen_start(&screen, (sim_area_t){10, 10, 20, 20});
    TEST_ASSERT_EQUAL_INT(2, screen.overlap_count);
}

// Parcours -------------------------------------------------------------------------------------------------

// Un petit code à tester : un appui bref dans le carré de gauche compte, un tracé donne son dernier point.
typedef struct {
    int taps, lifts, wheel_up;
    int x, y;
    int64_t checked_ms;
} counter_t;

static void count_event(const scenario_event_t *event, void *context)
{
    counter_t *counter = context;
    if (event->kind == SCENARIO_TOUCH) {
        counter->x = event->x;
        counter->y = event->y;
    } else if (event->kind == SCENARIO_LIFT) {
        counter->lifts++;
        counter->taps += counter->x < 30;
    } else if (event->kind == SCENARIO_WHEEL) {
        counter->wheel_up += event->wheel == SCENARIO_WHEEL_UP;
    }
}

static void check_one_tap(void *context)
{
    counter_t *counter = context;
    TEST_ASSERT_EQUAL_INT(1, counter->taps);
    counter->checked_ms = sim_clock_us(&sim_time) / 1000;
}

static void test_scenario_plays_gestures_in_order(void)
{
    counter_t counter = {0};
    scenario_tap(&scenario, 10, 10);
    scenario_wait(&scenario, 10000);
    scenario_call(&scenario, check_one_tap, &counter);
    scenario_tap(&scenario, 40, 10);
    scenario_wheel(&scenario, SCENARIO_WHEEL_UP);
    scenario_wait(&scenario, 5000);
    scenario_play(&scenario, NULL, count_event, &counter);
    TEST_ASSERT_EQUAL_INT(1, counter.taps);
    TEST_ASSERT_EQUAL_INT(2, counter.lifts);
    TEST_ASSERT_EQUAL_INT(1, counter.wheel_up);
    TEST_ASSERT_INT_WITHIN(150, 10000, counter.checked_ms);
    TEST_ASSERT_GREATER_THAN_INT64(15000000, sim_clock_us(&sim_time));
}

static void test_turning_stroke_goes_clockwise(void)
{
    sim_stroke_t stroke;
    sim_stroke_begin(&stroke, 30, 10);  // En haut d'un cercle de centre 30,20.
    sim_stroke_turn(&stroke, 30, 20, 90, 300);
    sim_stroke_point_t last = stroke.points[stroke.count - 1];
    TEST_ASSERT_EQUAL_INT(40, last.x);
    TEST_ASSERT_EQUAL_INT(20, last.y);
    TEST_ASSERT_EQUAL_INT(300, last.ms);
}

static void test_recorded_stroke_is_replayed(void)
{
    static sim_stroke_t stroke;
    counter_t counter = {0};
    FILE *file = fopen(WORK_DIR "/stroke.csv", "w");
    TEST_ASSERT_NOT_NULL(file);
    fputs("# ms,x,y\n0,5,5\n21,8,9\n\n43,12,14\n", file);
    fclose(file);
    sim_stroke_read(&stroke, WORK_DIR "/stroke.csv");
    scenario_stroke(&scenario, &stroke);
    scenario_play(&scenario, NULL, count_event, &counter);
    TEST_ASSERT_EQUAL_INT(12, counter.x);
    TEST_ASSERT_EQUAL_INT(14, counter.y);
    TEST_ASSERT_EQUAL_INT(1, counter.lifts);
}

static void random_gestures(random_t *random)
{
    counter_t counter = {0};
    sim_clock_init(&sim_time, 0);
    scenario_init(&scenario, &sim_time);
    for (int i = 0; i < 20; i++) {
        scenario_random_gesture(&scenario, random, 60, 40);
    }
    scenario_play(&scenario, NULL, count_event, &counter);
    TEST_ASSERT_TRUE(scenario_is_over(&scenario));
    TEST_ASSERT_TRUE(counter.taps <= counter.lifts);
}

static void test_random_gestures(void)
{
    random_runs(200, random_gestures);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_clock_stops_around_a_deadline);
    RUN_TEST(test_paris_time_changes);
    RUN_TEST(test_paris_time_round_trip);
    RUN_TEST(test_random_runs);
    RUN_TEST(test_same_seed_gives_the_same_draw);
    RUN_TEST(test_reference_matches);
    RUN_TEST(test_one_changed_pixel_is_found);
    RUN_TEST(test_missing_reference_is_found);
    RUN_TEST(test_logo_notice_is_in_the_file);
    RUN_TEST(test_screen_shows_a_drawing_only_at_its_end);
    RUN_TEST(test_screen_counts_overlapping_drawings);
    RUN_TEST(test_scenario_plays_gestures_in_order);
    RUN_TEST(test_turning_stroke_goes_clockwise);
    RUN_TEST(test_recorded_stroke_is_replayed);
    RUN_TEST(test_random_gestures);
    return UNITY_END();
}
