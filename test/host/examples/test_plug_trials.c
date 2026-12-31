// SPDX-License-Identifier: MPL-2.0
//
// Les essais faits sur la vraie prise, rejoués sur la prise simulée. Le firmware d'essai
// trials/plug_schedule n'est pas modifié. La prise simulée est juste si elle donne le même résultat que la
// vraie, y compris là où la vraie a un défaut : ces essais-là doivent échouer.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sim_clock.h"
#include "sim_plug.h"
#include "trial.h"
#include "unity.h"

static sim_clock_t sim_time;
static sim_plug_t plug;
static char journal[200000];
static size_t journal_length;

// Liaison Bluetooth --------------------------------------------------------------------------

esp_err_t plug_link_connect(const plug_address_t *address, plug_link_mode_t mode)
{
    (void)address;
    (void)mode;
    return sim_plug_connect(&plug) ? ESP_OK : ESP_ERR_TIMEOUT;
}

void plug_link_disconnect(void)
{
    sim_plug_disconnect(&plug);
}

bool plug_link_is_connected(void)
{
    return sim_plug_is_connected(&plug);
}

esp_err_t plug_link_call(const char *method, const char *params, char *response, size_t size)
{
    static char request[1024];
    snprintf(request, sizeof(request), "{\"id\":1,\"src\":\"chaudavant\",\"method\":\"%s\"%s%s}", method,
             params ? ",\"params\":" : "", params ? params : "");
    sim_plug_result_t result = sim_plug_call(&plug, request, response, size);
    return result == SIM_PLUG_ANSWERED  ? ESP_OK
           : result == SIM_PLUG_NO_LINK ? ESP_ERR_INVALID_STATE
                                        : ESP_ERR_TIMEOUT;
}

// Le Metro, simulé --------------------------------------------------------------------------

static int64_t now_ms(void)
{
    return sim_clock_ms(&sim_time);
}

static void wait_ms(int ms)
{
    sim_clock_advance(&sim_time, ms);
}

static bool stopped(void)
{
    return false;
}

static void cut_power(sim_plug_t *target)
{
    sim_plug_cut_power(target);
    sim_clock_advance(&sim_time, 10 * SIM_SECOND_MS);
    sim_plug_restore_power(target);
}

// Le journal de l'essai. Une ligne qui commence par >>> demande un geste : on le fait.
__attribute__((format(printf, 1, 2))) static void say(const char *format, ...)
{
    char line[600];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    int length = snprintf(journal + journal_length, sizeof(journal) - journal_length, "%s\n", line);
    journal_length += length;
    TEST_ASSERT_TRUE_MESSAGE(journal_length < sizeof(journal), "Journal plein");
    if (strstr(line, "DÉBRANCHER")) {
        cut_power(&plug);
    } else if (strstr(line, "APPUYER")) {
        sim_plug_press_button(&plug);
    }
}

static void set_now(int64_t ms)
{
    (void)ms;
}

static bool clock_is_exact(void)
{
    return true;
}

static void save_state(const long_state_t *state)
{
    (void)state;
}

static void save_record(const record_t *record)
{
    (void)record;
}

static bool share(char *params, size_t size)
{
    snprintf(params, size, "{\"config\":{\"sta\":{\"enable\":true}}}");
    return true;
}

static bool wait_guest(int timeout_ms)
{
    (void)timeout_ms;
    return true;
}

static void unshare(void) {}

static const trial_port_t PORT = {now_ms,     wait_ms,     stopped, say,        set_now, clock_is_exact,
                                  save_state, save_record, share,   wait_guest, unshare};

// ----------------------------------------------------------------------------------------------

void setUp(void)
{
    static const plug_address_t ADDRESS;
    // Comme sur le Metro. La règle est écrite en toutes lettres : le test ne dépend pas des fuseaux installés.
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    sim_clock_init(&sim_time, sim_paris_ms(2026, 12, 31, 0, 0, 0));
    sim_plug_init(&plug, &sim_time);
    plug.connect_ms = SIM_PLUG_REAL_CONNECT_MS;
    plug.call_ms = SIM_PLUG_REAL_CALL_MS;
    trial_init(&PORT, &ADDRESS);
    journal_length = 0;
    journal[0] = '\0';
}

void tearDown(void) {}

static void run(const char *name, int argument)
{
    for (int i = 0; i < TRIAL_COUNT; i++) {
        if (strcmp(TRIALS[i].name, name) == 0) {
            TRIALS[i].run(argument);
            return;
        }
    }
    TEST_FAIL_MESSAGE("Essai inconnu");
}

static void expect_text(const char *text)
{
    if (!strstr(journal, text)) {
        printf("%s\nAttendu dans ce journal : %s\n", journal, text);
        TEST_FAIL_MESSAGE("L'essai ne donne pas le même résultat que sur la vraie prise");
    }
}

static void expect_success(void)
{
    if (strstr(journal, "ÉCHEC") || !strstr(journal, " : OK. ")) {
        printf("%s", journal);
        TEST_FAIL_MESSAGE("L'essai a réussi sur la vraie prise");
    }
}

static void test_schedule_trials_succeed(void)
{
    static const char *const NAMES[] = {"exec", "replace", "midnight", "repeat", "dated", "partial"};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        run(NAMES[i], 0);
        expect_success();
    }
}

static void test_timer_trials_succeed(void)
{
    run("timers", 0);
    expect_success();
    expect_text("Après la durée : ÉTEINTE, source timer, durée 0 s");
    expect_text("Avant la plage : ALLUMÉE, source GATTS, durée 180 s");
}

static void test_button_trials_succeed(void)
{
    run("button", 0);
    run("presses", 0);
    expect_success();
    expect_text("Avant la fin de la plage : ÉTEINTE, source button");
}

static void test_power_cut_trials_succeed(void)
{
    run("outage", 0);
    run("blind", 0);
    expect_success();
    expect_text("Après la coupure : ÉTEINTE, source init");
    expect_text("La tâche s'est exécutée : ALLUMÉE, source loopback, durée 0 s");
    expect_text("heure INCONNUE");
}

static void test_internal_clock_is_the_real_one(void)
{
    run("hidden", 0);
    expect_text("tâche datée d'aujourd'hui, mois : aucune tâche exécutée");
    expect_text("Heure interne, heure : 8\n");
    expect_text("Heure interne, jour : 9\n");
    expect_text("Heure interne, mois : 12\n");
}

static void test_time_change_trials_succeed_when_the_time_is_set_after(void)
{
    static const char *const NAMES[] = {"dst_days", "spring_reset", "autumn", "autumn_reset", "spring_net"};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); i++) {
        run(NAMES[i], 0);
        expect_success();
    }
}

// Le défaut de la vraie prise. Elle a donné les mêmes nombres d'échecs, le 2026-12-31.
static void test_plug_misses_its_jobs_when_it_crosses_summer_time_alone(void)
{
    static const struct {
        const char *name, *result;
    } TRIALS_SEEN[] = {
        {"spring", " : ÉCHEC. 18 relevés, 4 échecs, 0 sans réponse"},
        {"spring_late", " : ÉCHEC. 90 relevés, 3 échecs, 0 sans réponse"},
        {"spring_day", " : ÉCHEC. 167 relevés, 6 échecs, 0 sans réponse"},
        {"spring_off", " : ÉCHEC. 19 relevés, 6 échecs, 0 sans réponse"},
    };
    for (size_t i = 0; i < sizeof(TRIALS_SEEN) / sizeof(TRIALS_SEEN[0]); i++) {
        journal_length = 0;
        run(TRIALS_SEEN[i].name, 0);
        expect_text(TRIALS_SEEN[i].result);
    }
}

static void test_job_of_the_missing_hour_runs_one_hour_later(void)
{
    run("spring_gap", 0);
    expect_text("Changement : ALLUMÉE, source loopback");
    expect_text("Changement : ÉTEINTE, source loopback");
    expect_text("heure 28/03 03:30:");
}

// La vraie prise avait 2,5 s d'avance après 24 heures.
static void test_clock_drifts_like_the_real_one(void)
{
    run("long", 24);
    expect_success();
    int64_t gap = sim_plug_ms(&plug) - sim_clock_ms(&sim_time);
    TEST_ASSERT_INT_WITHIN(150, 2500, gap);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_schedule_trials_succeed);
    RUN_TEST(test_timer_trials_succeed);
    RUN_TEST(test_button_trials_succeed);
    RUN_TEST(test_power_cut_trials_succeed);
    RUN_TEST(test_internal_clock_is_the_real_one);
    RUN_TEST(test_time_change_trials_succeed_when_the_time_is_set_after);
    RUN_TEST(test_plug_misses_its_jobs_when_it_crosses_summer_time_alone);
    RUN_TEST(test_job_of_the_missing_hour_runs_one_hour_later);
    RUN_TEST(test_clock_drifts_like_the_real_one);
    return UNITY_END();
}
