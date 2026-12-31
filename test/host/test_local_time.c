// SPDX-License-Identifier: MPL-2.0
// Heure locale, heure d'été et heure d'hiver. L'heure de Paris simulée sert de référence.
#include "local_time.h"
#include "sim_clock.h"
#include "unity.h"

#define HOUR 3600

void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
}

void tearDown(void)
{
}

// Une plage de 14:00 garde son heure locale la veille, le jour même et le lendemain du changement.
static void check_slot_around(int month, int day)
{
    for (int i = -1; i <= 1; i++) {
        int64_t start = sim_paris_ms(2027, month, day + i, 14, 0, 0) / 1000;
        local_time_t local = local_from_utc(start);
        TEST_ASSERT_EQUAL_INT(day + i, day_of_month(local.date));
        TEST_ASSERT_EQUAL_INT(14 * HOUR, local.second);
        TEST_ASSERT_EQUAL_INT64(start, utc_from_local(local.date, local.second));
    }
}

static void test_HOR_02_slot_keeps_its_hour_in_spring(void)
{
    check_slot_around(3, 28);
}

static void test_HOR_02_slot_keeps_its_hour_in_autumn(void)
{
    check_slot_around(10, 30); // Le changement a lieu le 31.
}

static void test_HOR_02_day_of_the_summer_change(void)
{
    int64_t change = sim_paris_summer_start_s(2027);
    TEST_ASSERT_FALSE(summer_time_started_today(change - 1));
    TEST_ASSERT_TRUE(summer_time_started_today(change));
    TEST_ASSERT_TRUE(summer_time_started_today(change + 20 * HOUR));
    TEST_ASSERT_FALSE(summer_time_started_today(change + 24 * HOUR));
    TEST_ASSERT_FALSE(summer_time_started_today(sim_paris_winter_start_s(2027) + HOUR));
}

static void test_HOR_02_instant_of_the_summer_change(void)
{
    int64_t change = sim_paris_summer_start_s(2027), winter = sim_paris_winter_start_s(2027);
    TEST_ASSERT_EQUAL_INT64(change, summer_time_start(change - 1800, change));
    TEST_ASSERT_EQUAL_INT64(change, summer_time_start(change - 1, change + 1799));
    TEST_ASSERT_EQUAL_INT64(0, summer_time_start(change - 1800, change - 1));
    TEST_ASSERT_EQUAL_INT64(0, summer_time_start(change, change + 1800)); // Déjà passé.
    TEST_ASSERT_EQUAL_INT64(0, summer_time_start(winter - 900, winter + 900));
}

static void test_HOR_02_every_hour_of_ten_years(void)
{
    int64_t end = sim_paris_ms(2036, 1, 1, 0, 0, 0) / 1000;
    for (int64_t utc = sim_paris_ms(2026, 1, 1, 0, 0, 0) / 1000; utc < end; utc += HOUR) {
        sim_date_t date = sim_paris_date(utc * 1000);
        local_time_t local = local_from_utc(utc);
        TEST_ASSERT_EQUAL_INT(date.hour * HOUR, local.second);
        TEST_ASSERT_EQUAL_INT(date.day, day_of_month(local.date));
        TEST_ASSERT_EQUAL_INT((utc + sim_paris_offset_s(utc)) / (24 * HOUR), local.date);
    }
}

static void test_HOR_02_midnight_at_the_end_of_a_day(void)
{
    int32_t date = local_from_utc(sim_paris_ms(2027, 12, 31, 12, 0, 0) / 1000).date;
    TEST_ASSERT_EQUAL_INT64(sim_paris_ms(2028, 1, 1, 0, 0, 0) / 1000, utc_from_local(date, 24 * HOUR));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_HOR_02_slot_keeps_its_hour_in_spring);
    RUN_TEST(test_HOR_02_slot_keeps_its_hour_in_autumn);
    RUN_TEST(test_HOR_02_day_of_the_summer_change);
    RUN_TEST(test_HOR_02_instant_of_the_summer_change);
    RUN_TEST(test_HOR_02_every_hour_of_ten_years);
    RUN_TEST(test_HOR_02_midnight_at_the_end_of_a_day);
    return UNITY_END();
}
