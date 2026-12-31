// SPDX-License-Identifier: MPL-2.0
// Heures permises et réglage des heures.
#include "slots.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define SPAN(h1, m1, h2, m2) ((span_t){AT(h1, m1), AT(h2, m2)})

void setUp(void)
{
}

void tearDown(void)
{
}

static void assert_span(span_t expected, span_t actual)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(expected.start, actual.start, "début");
    TEST_ASSERT_EQUAL_INT_MESSAGE(expected.end, actual.end, "fin");
}

// Réglages à partir d'une plage de 8:00 à 9:00.
static const span_t INITIAL = SPAN(8, 0, 9, 0);

static void test_PLG_01_1_five_minute_steps(void)
{
    TEST_ASSERT_TRUE(span_is_valid(SPAN(0, 0, 24, 0)));
    TEST_ASSERT_TRUE(span_is_valid(SPAN(8, 5, 9, 55)));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(8, 1, 9, 0)));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(8, 0, 9, 4)));
    TEST_ASSERT_FALSE(span_is_valid((span_t){-5, 60}));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(23, 0, 24, 5)));
}

static void test_PLG_01_2_end_follows_start(void)
{
    TEST_ASSERT_FALSE(span_is_valid(SPAN(9, 0, 8, 0)));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(22, 0, 1, 0)));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(9, 0, 9, 0)));
}

static void test_SAI_07_1_later_start_moves_end(void)
{
    assert_span(SPAN(15, 0, 16, 0), span_with_start(INITIAL, AT(15, 0)));
}

static void test_SAI_07_2_earlier_end_moves_start(void)
{
    assert_span(SPAN(5, 0, 6, 0), span_with_end(INITIAL, AT(6, 0)));
}

static void test_SAI_07_3_other_hour_stays_when_allowed(void)
{
    assert_span(SPAN(8, 30, 9, 0), span_with_start(INITIAL, AT(8, 30)));
    assert_span(SPAN(8, 45, 9, 0), span_with_start(INITIAL, AT(8, 45)));
    assert_span(SPAN(8, 0, 8, 15), span_with_end(INITIAL, AT(8, 15)));
}

static void test_SAI_07_4_too_short_moves_other_hour(void)
{
    assert_span(SPAN(8, 50, 9, 50), span_with_start(INITIAL, AT(8, 50)));
}

static void test_SAI_07_5_slot_is_shortened_at_day_limits(void)
{
    assert_span(SPAN(23, 30, 24, 0), span_with_start(INITIAL, AT(23, 30)));
    assert_span(SPAN(0, 0, 0, 30), span_with_end(INITIAL, AT(0, 30)));
}

static void test_SAI_07_6_set_hour_gives_way_at_day_limits(void)
{
    assert_span(SPAN(23, 45, 24, 0), span_with_start(INITIAL, AT(23, 50)));
    assert_span(SPAN(0, 0, 0, 15), span_with_end(INITIAL, AT(0, 5)));
}

static void test_SAI_07_7_midnight_end_is_end_of_day(void)
{
    assert_span(SPAN(8, 0, 24, 0), span_with_end(INITIAL, AT(0, 0)));
}

static void test_SAI_07_8_other_hour_comes_back(void)
{
    // Chaque pas du réglage part des heures du début, donc 15:00 ne laisse pas de trace.
    assert_span(SPAN(15, 0, 16, 0), span_with_start(INITIAL, AT(15, 0)));
    assert_span(SPAN(8, 30, 9, 0), span_with_start(INITIAL, AT(8, 30)));
}

static void test_SAI_08_no_setting_gives_an_invalid_slot(void)
{
    TEST_ASSERT_TRUE(span_is_valid(SPAN(8, 0, 8, 15)));
    TEST_ASSERT_FALSE(span_is_valid(SPAN(8, 0, 8, 10)));
    // Toutes les plages possibles, réglées à toutes les heures possibles.
    for (int start = 0; start < DAY_END; start += SLOT_STEP) {
        for (int end = start + SLOT_MIN; end <= DAY_END; end += SLOT_STEP) {
            for (int hour = 0; hour <= DAY_END; hour += SLOT_STEP) {
                span_t slot = {start, end};
                if (!span_is_valid(span_with_start(slot, hour)) ||
                    !span_is_valid(span_with_end(slot, hour))) {
                    TEST_FAIL_MESSAGE("un réglage donne une plage interdite");
                }
            }
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_01_1_five_minute_steps);
    RUN_TEST(test_PLG_01_2_end_follows_start);
    RUN_TEST(test_SAI_07_1_later_start_moves_end);
    RUN_TEST(test_SAI_07_2_earlier_end_moves_start);
    RUN_TEST(test_SAI_07_3_other_hour_stays_when_allowed);
    RUN_TEST(test_SAI_07_4_too_short_moves_other_hour);
    RUN_TEST(test_SAI_07_5_slot_is_shortened_at_day_limits);
    RUN_TEST(test_SAI_07_6_set_hour_gives_way_at_day_limits);
    RUN_TEST(test_SAI_07_7_midnight_end_is_end_of_day);
    RUN_TEST(test_SAI_07_8_other_hour_comes_back);
    RUN_TEST(test_SAI_08_no_setting_gives_an_invalid_slot);
    return UNITY_END();
}
