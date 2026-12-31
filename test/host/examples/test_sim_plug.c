// SPDX-License-Identifier: MPL-2.0
//
// Exemple : les pannes de la prise simulée, et une suite au hasard.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "random_runs.h"
#include "sim_clock.h"
#include "sim_plug.h"
#include "unity.h"

#define SWITCH_JOB(hour_minute, on) \
    "{\"enable\":true,\"timespec\":\"0 " hour_minute " * * *\",\"calls\":[{\"method\":\"Switch.Set\"," \
    "\"params\":{\"id\":0,\"on\":" on "}}]}"

static sim_clock_t sim_time;
static sim_plug_t plug;
static char response[8192];

static sim_plug_result_t call(const char *method, const char *params)
{
    static char request[1024];
    snprintf(request, sizeof(request), "{\"id\":7,\"src\":\"test\",\"method\":\"%s\",\"params\":%s}", method, params);
    return sim_plug_call(&plug, request, response, sizeof(response));
}

static void must_call(const char *method, const char *params)
{
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED, call(method, params));
    TEST_ASSERT_NULL_MESSAGE(strstr(response, "\"error\""), response);
}

static void expect_error(const char *method, const char *params, const char *code)
{
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED, call(method, params));
    TEST_ASSERT_NOT_NULL_MESSAGE(strstr(response, code), response);
}

static sim_plug_result_t set_time(void)
{
    char params[64];
    snprintf(params, sizeof(params), "{\"unixtime\":%.3f}", sim_clock_ms(&sim_time) / 1000.0);
    return call("Sys.SetTime", params);
}

// Une prise en service, à l'heure, avec une plage de 7:00 à 8:00.
void setUp(void)
{
    sim_clock_init(&sim_time, sim_paris_ms(2027, 1, 4, 20, 0, 0));
    sim_plug_init(&plug, &sim_time);
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    must_call("Sys.SetConfig", "{\"config\":{\"location\":{\"tz\":\"Europe/Paris\"}}}");
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED, set_time());
    must_call("Schedule.Create", SWITCH_JOB("0 7", "true"));
    must_call("Schedule.Create", SWITCH_JOB("0 8", "false"));
}

void tearDown(void) {}

static void go_to(int day, int hour, int minute, int second)
{
    sim_clock_go_to(&sim_time, sim_paris_ms(2027, 1, day, hour, minute, second));
}

static void test_same_day_repeats_for_a_month(void)
{
    sim_plug_set_drift(&plug, 0);
    sim_clock_advance(&sim_time, 30 * SIM_DAY_MS);
    TEST_ASSERT_EQUAL_INT(60, sim_plug_change_count(&plug));
    TEST_ASSERT_EQUAL_INT64(sim_paris_ms(2027, 1, 5, 7, 0, 0), sim_plug_change(&plug, 0).at_ms);
    TEST_ASSERT_EQUAL_INT64(sim_paris_ms(2027, 2, 3, 8, 0, 0), sim_plug_change(&plug, 59).at_ms);
    TEST_ASSERT_EQUAL_STRING("loopback", sim_plug_change(&plug, 59).source);
}

static void test_job_runs_at_its_deadline(void)
{
    sim_plug_set_drift(&plug, 0);
    sim_clock_just_before(&sim_time, sim_paris_ms(2027, 1, 5, 7, 0, 0));
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    sim_clock_just_after(&sim_time, sim_paris_ms(2027, 1, 5, 7, 0, 0));
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
}

static void test_new_job_does_not_run_in_the_past(void)
{
    must_call("Schedule.DeleteAll", "{}");
    go_to(5, 12, 0, 0);
    must_call("Schedule.Create", SWITCH_JOB("0 7", "true"));
    go_to(6, 6, 59, 0);
    TEST_ASSERT_EQUAL_INT(0, sim_plug_change_count(&plug));
}

static void test_drift_moves_the_jobs(void)
{
    sim_plug_set_drift(&plug, 86400);  // Une seconde par 1000 secondes, soit 0,1 %.
    go_to(5, 6, 59, 15);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    go_to(5, 6, 59, 25);  // 11 heures plus tard, elle avance de 39,6 s.
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
}

static void test_unreachable_plug_keeps_running(void)
{
    sim_plug_set_reachable(&plug, false);
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_NO_LINK, call("Switch.GetStatus", "{\"id\":0}"));
    TEST_ASSERT_FALSE(sim_plug_connect(&plug));
    go_to(5, 7, 30, 0);
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
    sim_plug_set_reachable(&plug, true);
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
}

// La liaison coupe : dans un cas, l'ordre n'est pas arrivé. Dans l'autre, il est exécuté sans qu'on le sache.
static void test_link_cut_between_two_commands(void)
{
    sim_plug_cut_link_after(&plug, 1, SIM_PLUG_LOSE_REQUEST);
    must_call("Switch.GetStatus", "{\"id\":0}");
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_NO_ANSWER, call("Switch.Set", "{\"id\":0,\"on\":true}"));
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_NO_LINK, call("Switch.Set", "{\"id\":0,\"on\":true}"));

    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    sim_plug_cut_link_after(&plug, 0, SIM_PLUG_LOSE_ANSWER);
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_NO_ANSWER, call("Switch.Set", "{\"id\":0,\"on\":true}"));
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
    TEST_ASSERT_EQUAL_STRING("GATTS", sim_plug_source(&plug));

    // Une seule coupure par appel.
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    must_call("Switch.GetStatus", "{\"id\":0}");
}

static void test_power_cut_loses_the_time_and_keeps_the_jobs(void)
{
    go_to(5, 7, 30, 0);
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
    sim_plug_cut_power(&plug);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    TEST_ASSERT_FALSE(sim_plug_connect(&plug));
    sim_clock_advance(&sim_time, SIM_MINUTE_MS);
    sim_plug_restore_power(&plug);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    TEST_ASSERT_FALSE(sim_plug_knows_time(&plug));
    TEST_ASSERT_EQUAL_INT(2, sim_plug_job_count(&plug));
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    must_call("Sys.GetStatus", "null");
    TEST_ASSERT_NOT_NULL(strstr(response, "\"time\":null,\"unixtime\":null"));
    // Son horloge interne repart de 8:06:25 : elle croit la plage passée.
    TEST_ASSERT_EQUAL_INT(8, sim_paris_date(sim_plug_ms(&plug)).hour);
}

static void test_button_wins_until_the_next_job(void)
{
    go_to(5, 7, 30, 0);
    sim_plug_press_button(&plug);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    TEST_ASSERT_EQUAL_STRING("button", sim_plug_source(&plug));
    go_to(6, 7, 30, 0);
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
}

// EXE-05 s'appuie sur cette durée.
static void test_switch_on_for_one_hour(void)
{
    must_call("Switch.Set", "{\"id\":0,\"on\":true,\"toggle_after\":3600}");
    TEST_ASSERT_EQUAL_STRING("{\"id\":7,\"src\":\"shellyplugmg3-000000000000\",\"dst\":\"test\",\"result\":{\"was_on\":false}}",
                             response);
    TEST_ASSERT_TRUE(sim_plug_goes_off_within(&plug, 2));
    sim_clock_advance(&sim_time, SIM_HOUR_MS - 1);
    TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
    sim_clock_advance(&sim_time, 1);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
    TEST_ASSERT_EQUAL_STRING("timer", sim_plug_source(&plug));
}

static void test_errors_are_those_of_the_api(void)
{
    expect_error("Switch.Set", "{\"on\":true}", "\"code\":-103");
    expect_error("Switch.Set", "{\"id\":0}", "\"code\":-103");
    expect_error("Schedule.Delete", "{\"id\":99}", "\"code\":-105");
    expect_error("Schedule.Create", SWITCH_JOB("61 7", "true"), "\"code\":-103");
    for (int i = sim_plug_job_count(&plug); i < SIM_PLUG_JOBS; i++) {
        must_call("Schedule.Create", SWITCH_JOB("0 9", "false"));
    }
    expect_error("Schedule.Create", SWITCH_JOB("0 9", "false"), "\"code\":-108");
    must_call("Schedule.List", "null");
}

// Un relevé remplace une partie d'une tâche. Un refus ne change rien.
static void test_update_changes_one_job(void)
{
    must_call("Schedule.Update", "{\"id\":1,\"timespec\":\"0 30 6 * * *\"}");
    expect_error("Schedule.Update", "{\"id\":1,\"timespec\":\"0 30 25 * * *\"}", "\"code\":-103");
    must_call("Schedule.List", "null");
    TEST_ASSERT_NOT_NULL(strstr(response, "{\"id\":1,\"enable\":true,\"timespec\":\"0 30 6 * * *\",\"calls\":[{\"method\":"
                                          "\"Switch.Set\",\"params\":{\"id\":0,\"on\":true}}]}"));
    must_call("Schedule.Update", "{\"id\":1,\"enable\":false}");
    go_to(5, 7, 30, 0);
    TEST_ASSERT_FALSE(sim_plug_is_on(&plug));
}

// Exemple de règle toujours vraie : chaque allumage porte sa durée, comme le prévoit specs/design.md. Quelles que
// soient les pannes, la prise ne reste donc jamais allumée sans extinction prévue. Le bouton est à part :
// hors plage, il allume sans limite.
static void random_faults(random_t *random)
{
    setUp();
    must_call("Schedule.DeleteAll", "null");
    for (int i = random_between(random, 1, 5); i > 0; i--) {
        char params[256];
        // Rien entre 0:00 et 1:00 : des plages qui se suivent jour et nuit n'éteindraient jamais la prise.
        int start = random_between(random, 60, 1424), length = random_between(random, 15, 1440 - start);
        snprintf(params, sizeof(params),
                 "{\"timespec\":\"0 %d %d * * *\",\"calls\":[{\"method\":\"Switch.Set\",\"params\":{\"id\":0,\"on\":true,"
                 "\"toggle_after\":%d}}]}",
                 start % 60, start / 60, length * 60);
        must_call("Schedule.Create", params);
    }
    for (int i = 0; i < 15; i++) {
        sim_clock_advance(&sim_time, random_between(random, 0, 600) * SIM_MINUTE_MS);
        switch (random_between(random, 0, 4)) {
        case 0:
            sim_plug_cut_power(&plug);
            break;
        case 1:
            sim_plug_restore_power(&plug);
            break;
        case 2:
            sim_plug_cut_link_after(&plug, random_between(random, 0, 1), random_between(random, 0, 1));
            break;
        case 3:
            if (sim_plug_connect(&plug)) {
                call("Switch.Set", "{\"id\":0,\"on\":true,\"toggle_after\":3600}");
            }
            break;
        case 4:
            if (sim_plug_connect(&plug)) {
                set_time();
            }
            break;
        }
        // Deux jours : après une remise à l'heure, une durée commencée à une heure fausse déborde sur la suite.
        TEST_ASSERT_TRUE_MESSAGE(sim_plug_goes_off_within(&plug, 49), "La prise reste allumée sans extinction prévue");
    }
}

static void test_random_faults_never_leave_the_plug_on(void)
{
    random_runs(300, random_faults);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_same_day_repeats_for_a_month);
    RUN_TEST(test_job_runs_at_its_deadline);
    RUN_TEST(test_new_job_does_not_run_in_the_past);
    RUN_TEST(test_drift_moves_the_jobs);
    RUN_TEST(test_unreachable_plug_keeps_running);
    RUN_TEST(test_link_cut_between_two_commands);
    RUN_TEST(test_power_cut_loses_the_time_and_keeps_the_jobs);
    RUN_TEST(test_button_wins_until_the_next_job);
    RUN_TEST(test_switch_on_for_one_hour);
    RUN_TEST(test_errors_are_those_of_the_api);
    RUN_TEST(test_update_changes_one_job);
    RUN_TEST(test_random_faults_never_leave_the_plug_on);
    return UNITY_END();
}
