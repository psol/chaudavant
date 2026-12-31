// SPDX-License-Identifier: MPL-2.0
// L'heure du contrôleur et celle de la prise, avec un serveur de temps et des horloges qui dérivent.
#include <inttypes.h>
#include <stdio.h>

#include "clock_check.h"
#include "local_time.h"
#include "rtc_registers.h"
#include "sim_clock.h"
#include "sim_plug.h"
#include "unity.h"

#define HOUR 3600
#define DAY (24 * HOUR)

static sim_clock_t exact; // L'heure exacte, que donne le serveur.
static sim_plug_t plug;
static bool server_up;
static int server_readings, server_tries;

// Le contrôleur : son horloge RTC compte des secondes entières, et dérive.
static clock_record_t record;
static int64_t rtc_set_at_us, rtc_set_to;
static double rtc_drift; // Secondes par jour.

static int64_t exact_utc(void)
{
    return sim_clock_ms(&exact) / 1000;
}

static int64_t controller_utc(void)
{
    double elapsed = (sim_clock_us(&exact) - rtc_set_at_us) / 1e6;
    return rtc_set_to + (int64_t)(elapsed * (1 + rtc_drift / DAY));
}

static void set_controller(int64_t utc)
{
    rtc_set_at_us = sim_clock_us(&exact);
    rtc_set_to = utc;
}

void setUp(void)
{
    sim_clock_init(&exact, sim_paris_ms(2027, 3, 10, 9, 30, 0));
    sim_plug_init(&plug, &exact);
    server_up = true;
    server_readings = server_tries = 0;
    rtc_drift = 0;
    set_controller(exact_utc());
    record = (clock_record_t){.known = true, .verified_at = exact_utc(), .tried_at = exact_utc()};
}

void tearDown(void)
{
}

static void set_plug(int64_t utc)
{
    char request[120], response[256];
    snprintf(request, sizeof(request),
             "{\"id\":1,\"src\":\"test\",\"method\":\"Sys.SetTime\",\"params\":{\"unixtime\":%" PRId64 "}}", utc);
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED, sim_plug_call(&plug, request, response, sizeof(response)));
    sim_plug_disconnect(&plug);
}

// Rend la correction.
static int64_t read_server(void)
{
    int64_t before = controller_utc();
    server_tries++;
    if (server_up) {
        server_readings++;
        set_controller(exact_utc());
    }
    clock_record_reading(&record, server_up, controller_utc());
    return controller_utc() - before;
}

// Un réveil, comme le fera la synchronisation. Rend la dernière action choisie pour la prise.
static plug_time_action_t wake_up(plug_sync_t sync)
{
    if (clock_reading_is_due(&record, controller_utc())) {
        read_server();
    }
    int64_t utc = controller_utc();
    const plug_report_t report = {.has_time = sim_plug_knows_time(&plug), .time = sim_plug_ms(&plug) / 1000};
    plug_time_action_t action = plug_time_action(&record, utc, &report, SERVER_NOT_ASKED, sync);
    if (action == PLUG_TIME_ASK_SERVER) {
        sim_clock_advance(&exact, 20 * SIM_SECOND_MS); // La lecture dure, et la prise n'est pas relue.
        utc += read_server();
        action = plug_time_action(&record, utc, &report, server_up ? SERVER_ANSWERED : SERVER_SILENT, sync);
        TEST_ASSERT_NOT_EQUAL(PLUG_TIME_ASK_SERVER, action);
    }
    if (action == PLUG_TIME_SET) {
        set_plug(controller_utc());
    }
    return action;
}

static int64_t plug_gap(void)
{
    return sim_plug_ms(&plug) / 1000 - exact_utc();
}

static int64_t controller_gap(void)
{
    return controller_utc() - exact_utc();
}

// Conflit d'heure ---------------------------------------------------------------------------

static void test_HOR_01_1_conflict_corrects_the_plug(void)
{
    set_plug(exact_utc() + 241);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_ORDINARY));
    TEST_ASSERT_INT64_WITHIN(1, 0, plug_gap());
    TEST_ASSERT_EQUAL_INT(1, server_readings);
}

// L'exemple de design.md : la prise est à l'heure, c'est le contrôleur qui retarde.
static void test_HOR_01_1_conflict_corrects_the_controller(void)
{
    set_plug(exact_utc() - 1);
    set_controller(exact_utc() - 241);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_ORDINARY));
    TEST_ASSERT_INT64_WITHIN(1, 0, controller_gap());
    TEST_ASSERT_EQUAL_INT64(-1, plug_gap());
}

static void test_HOR_01_1_conflict_corrects_both(void)
{
    set_plug(exact_utc() + 600);
    set_controller(exact_utc() - 600);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_ORDINARY));
    TEST_ASSERT_INT64_WITHIN(1, 0, controller_gap());
    TEST_ASSERT_INT64_WITHIN(1, 0, plug_gap());
}

static void test_HOR_01_2_conflict_without_server(void)
{
    server_up = false;
    set_plug(exact_utc() + 241);
    // Même le jour d'un envoi, et même si l'heure du contrôleur est vérifiée.
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_DAILY));
    TEST_ASSERT_EQUAL_INT(1, server_tries);
    TEST_ASSERT_EQUAL_INT64(241, plug_gap());
}

static void test_HOR_01_3_plug_without_time(void)
{
    server_up = false;
    sim_clock_advance(&exact, 3 * SIM_DAY_MS);
    TEST_ASSERT_FALSE(clock_is_verified(&record, controller_utc()));
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_ORDINARY));
    TEST_ASSERT_TRUE(sim_plug_knows_time(&plug));
    TEST_ASSERT_INT64_WITHIN(1, 0, plug_gap());
}

static void test_HOR_01_4_small_gap_is_normal(void)
{
    for (int gap = -60; gap <= 60; gap += 120) {
        set_plug(exact_utc() + gap);
        TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_ORDINARY));
        TEST_ASSERT_EQUAL_INT(0, server_tries);
        TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_DAILY));
        TEST_ASSERT_INT64_WITHIN(1, 0, plug_gap());
    }
    const plug_report_t late = {.has_time = true, .time = controller_utc() - 61};
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_ASK_SERVER,
                          plug_time_action(&record, controller_utc(), &late, SERVER_NOT_ASKED,
                                           PLUG_SYNC_ORDINARY));
}

static void test_HOR_01_small_gap_with_unverified_clock(void)
{
    server_up = false;
    sim_clock_advance(&exact, 2 * SIM_DAY_MS);
    set_plug(exact_utc() + 30);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_DAILY));
}

// Sans remise à l'heure, la prise manquerait les plages du jour. L'heure du contrôleur suffit, à 60 secondes près.
static void test_EXE_06_6_summer_time_with_unverified_clock(void)
{
    server_up = false;
    sim_clock_go_to(&exact, sim_paris_ms(2027, 3, 28, 3, 0, 30));
    set_plug(exact_utc() + 5);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_SUMMER_TIME));
    // Un conflit d'heure reste un conflit.
    set_plug(exact_utc() + 241);
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_SUMMER_TIME));
}

// Sans aucune lecture réussie, il n'y a pas de délai : le premier échec se voit tout de suite.
static void test_HOR_01_never_verified(void)
{
    record = (clock_record_t){.known = true};
    server_up = false;
    TEST_ASSERT_FALSE(clock_is_verified(&record, controller_utc()));
    wake_up(PLUG_SYNC_ORDINARY);
    TEST_ASSERT_EQUAL_INT(1, server_tries);
    TEST_ASSERT_FALSE(clock_is_verified(&record, controller_utc()));
}

// Une batterie vide efface l'heure du contrôleur : il ne donne jamais à la prise une heure inventée.
static void test_HOR_01_controller_without_time(void)
{
    record = (clock_record_t){0};
    set_controller(0);
    server_up = false;
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_KEEP, wake_up(PLUG_SYNC_DAILY));
    TEST_ASSERT_FALSE(sim_plug_knows_time(&plug));
    server_up = true;
    TEST_ASSERT_EQUAL_INT(PLUG_TIME_SET, wake_up(PLUG_SYNC_DAILY));
    TEST_ASSERT_INT64_WITHIN(1, 0, plug_gap());
}

// Durées ------------------------------------------------------------------------------------

static void test_HOR_01_verified_for_24_hours(void)
{
    int64_t start = exact_utc();
    TEST_ASSERT_TRUE(clock_is_verified(&record, start + DAY - 1));
    TEST_ASSERT_FALSE(clock_is_verified(&record, start + DAY));
    TEST_ASSERT_FALSE(clock_is_verified(&record, start - 1));
    // Un essai manqué ne change pas la date de la dernière lecture.
    clock_record_reading(&record, false, start + HOUR);
    TEST_ASSERT_EQUAL_INT64(start, record.verified_at);
}

static void test_HOR_01_several_tries_before_24_hours(void)
{
    server_up = false;
    set_plug(exact_utc());
    int64_t start = exact_utc();
    while (exact_utc() < start + DAY) {
        wake_up(PLUG_SYNC_ORDINARY);
        // Les premiers échecs ne se voient pas : la dernière lecture suffit encore.
        TEST_ASSERT_TRUE(clock_is_verified(&record, controller_utc()));
        sim_clock_advance(&exact, 30 * SIM_MINUTE_MS);
    }
    TEST_ASSERT_EQUAL_INT(4, server_tries);
    TEST_ASSERT_FALSE(clock_is_verified(&record, controller_utc()));
    TEST_ASSERT_EQUAL_INT64(start, record.verified_at); // Ce que l'écran affiche : « depuis quand ».
    // Le réseau revient : l'heure est vérifiée en une heure au plus.
    server_up = true;
    wake_up(PLUG_SYNC_ORDINARY);
    sim_clock_advance(&exact, 30 * SIM_MINUTE_MS);
    wake_up(PLUG_SYNC_ORDINARY);
    TEST_ASSERT_EQUAL_INT(1, server_readings);
    TEST_ASSERT_TRUE(clock_is_verified(&record, controller_utc()));
}

static void check_30_days(double controller_drift, double plug_drift_ms)
{
    setUp();
    rtc_drift = controller_drift;
    sim_plug_set_drift(&plug, plug_drift_ms);
    wake_up(PLUG_SYNC_ORDINARY);
    for (int wake = 1; wake <= 30 * 48; wake++) {
        sim_clock_advance(&exact, 30 * SIM_MINUTE_MS);
        TEST_ASSERT_INT64_WITHIN(60, 0, plug_gap());
        TEST_ASSERT_INT64_WITHIN(60, 0, controller_gap());
        wake_up(wake % 48 == 0 ? PLUG_SYNC_DAILY : PLUG_SYNC_ORDINARY);
        TEST_ASSERT_TRUE(clock_is_verified(&record, controller_utc()));
    }
    TEST_ASSERT_INT_WITHIN(1, 36, server_readings); // Une lecture toutes les 20 heures, sans conflit.
}

static void test_HOR_01_30_days_with_drifting_clocks(void)
{
    check_30_days(2, SIM_PLUG_REAL_DRIFT_MS);
    check_30_days(-10, SIM_PLUG_REAL_DRIFT_MS);
    check_30_days(20, -20000);
}

// Horloge RTC -------------------------------------------------------------------------------

static void test_rtc_registers_keep_every_day(void)
{
    // Un autre fuseau ne change rien : l'horloge RTC est en UTC.
    local_time_set_zone(TIMEZONE_PARIS);
    int64_t end = sim_paris_ms(2099, 12, 31, 12, 0, 0) / 1000;
    for (int64_t utc = EARLIEST_UTC; utc < end; utc += DAY + 3661) {
        uint8_t registers[RTC_REGISTER_COUNT];
        int64_t read = 0;
        rtc_registers_from_utc(utc, registers);
        registers[3] |= 0xC0; // Bits sans signification.
        TEST_ASSERT_TRUE(rtc_registers_to_utc(registers, &read));
        TEST_ASSERT_EQUAL_INT64(utc, read);
    }
}

static void test_rtc_registers_of_a_known_date(void)
{
    // Mercredi 13 janvier 2027, 18:45:09 à Paris.
    const uint8_t expected[RTC_REGISTER_COUNT] = {0x09, 0x45, 0x17, 0x13, 3, 0x01, 0x27};
    uint8_t registers[RTC_REGISTER_COUNT];
    rtc_registers_from_utc(sim_paris_ms(2027, 1, 13, 18, 45, 9) / 1000, registers);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, registers, RTC_REGISTER_COUNT);
}

static void test_rtc_registers_refuse_a_lost_time(void)
{
    static const uint8_t LOST[][RTC_REGISTER_COUNT] = {
        {0x89, 0x45, 0x17, 0x13, 3, 0x01, 0x27}, // Alimentation trop basse.
        {0x00, 0x00, 0x00, 0x01, 6, 0x01, 0x00}, // 2000.
        {0x00, 0x00, 0x00, 0x30, 2, 0x02, 0x27}, // 30 février.
        {0x00, 0x00, 0x00, 0x01, 2, 0x13, 0x27}, // Mois 13.
        {0x00, 0x00, 0x00, 0x01, 2, 0x00, 0x27},
        {0x7F, 0x7F, 0x3F, 0x3F, 7, 0x1F, 0xFF},
    };
    for (size_t i = 0; i < sizeof(LOST) / sizeof(LOST[0]); i++) {
        int64_t utc;
        TEST_ASSERT_FALSE(rtc_registers_to_utc(LOST[i], &utc));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_HOR_01_1_conflict_corrects_the_plug);
    RUN_TEST(test_HOR_01_1_conflict_corrects_the_controller);
    RUN_TEST(test_HOR_01_1_conflict_corrects_both);
    RUN_TEST(test_HOR_01_2_conflict_without_server);
    RUN_TEST(test_HOR_01_3_plug_without_time);
    RUN_TEST(test_HOR_01_4_small_gap_is_normal);
    RUN_TEST(test_HOR_01_small_gap_with_unverified_clock);
    RUN_TEST(test_EXE_06_6_summer_time_with_unverified_clock);
    RUN_TEST(test_HOR_01_never_verified);
    RUN_TEST(test_HOR_01_controller_without_time);
    RUN_TEST(test_HOR_01_verified_for_24_hours);
    RUN_TEST(test_HOR_01_several_tries_before_24_hours);
    RUN_TEST(test_HOR_01_30_days_with_drifting_clocks);
    RUN_TEST(test_rtc_registers_keep_every_day);
    RUN_TEST(test_rtc_registers_of_a_known_date);
    RUN_TEST(test_rtc_registers_refuse_a_lost_time);
    return UNITY_END();
}
