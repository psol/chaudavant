// SPDX-License-Identifier: MPL-2.0
//
// Exemple : l'essai plug_revision, fait sur la vraie prise le 2026-12-31, rejoué sur la prise simulée. Il
// vérifie lui-même ce que fait la prise. Ici, on vérifie qu'il donne les mêmes résultats.
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "sim_clock.h"
#include "sim_plug.h"
#include "trial.h"
#include "unity.h"

static sim_clock_t sim_time;
static sim_plug_t plug;
static char journal[65536];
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
    return sim_plug_call(&plug, request, response, size) == SIM_PLUG_ANSWERED ? ESP_OK : ESP_ERR_TIMEOUT;
}

// Le M5Paper, simulé --------------------------------------------------------------------------

static int64_t now_ms(void)
{
    return sim_clock_ms(&sim_time);
}

static void wait_ms(int ms)
{
    sim_clock_advance(&sim_time, ms);
}

// Le journal de l'essai. Une ligne qui commence par >>> demande un geste : on le fait.
__attribute__((format(printf, 1, 2))) static void say(const char *format, ...)
{
    size_t room = sizeof(journal) - journal_length;
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(journal + journal_length, room, format, arguments);
    va_end(arguments);
    TEST_ASSERT_TRUE_MESSAGE(length + 2 < (int)room, "Journal plein");
    const char *line = journal + journal_length;
    bool press = strstr(line, ">>> Appuyer") != NULL, cut = strstr(line, ">>> Débrancher") != NULL;
    journal_length += length;
    strcpy(journal + journal_length++, "\n");
    if (press) {
        sim_plug_press_button(&plug);
    } else if (cut) {
        sim_plug_cut_power(&plug);
        sim_clock_advance(&sim_time, 5 * SIM_SECOND_MS);
        sim_plug_restore_power(&plug);
    }
}

static void show(const char *first, const char *second)
{
    (void)first;
    (void)second;
}

// ----------------------------------------------------------------------------------------------

void setUp(void)
{
    sim_clock_init(&sim_time, sim_paris_ms(2026, 12, 31, 9, 0, 0));
    sim_plug_init(&plug, &sim_time);
    plug.connect_ms = SIM_PLUG_REAL_CONNECT_MS;
    plug.call_ms = SIM_PLUG_REAL_CALL_MS;
    journal_length = 0;
    journal[0] = '\0';
    sim_clock_advance(&sim_time, SIM_HOUR_MS);
}

void tearDown(void) {}

static trial_result_t run(bool by_hand)
{
    static const trial_port_t PORT = {now_ms, wait_ms, say, show};
    static const plug_address_t ADDRESS;
    trial_result_t result;
    bool complete = trial_run(&PORT, &ADDRESS, by_hand, &result);
    if (!complete || result.failures) {
        printf("%s", journal);
        TEST_FAIL_MESSAGE("L'essai a réussi sur la vraie prise");
    }
    TEST_ASSERT_EQUAL_INT(0, sim_plug_job_count(&plug));
    return result;
}

static void expect_text(const char *text)
{
    if (!strstr(journal, text)) {
        printf("%s\nAttendu dans ce journal : %s\n", journal, text);
        TEST_FAIL_MESSAGE("L'essai ne donne pas le même résultat que sur la vraie prise");
    }
}

static void test_same_days_and_years_as_the_real_plug(void)
{
    trial_result_t result = run(false);
    TEST_ASSERT_EQUAL_INT(71, result.checks);  // Autant que sur la vraie prise.
    static const char *const REFUSED[] = {
        "0 0 3 1-14,16-31 * *",   "0 3 1-14,16-31 * *", "0 0 3 1-3,5 * *",
        "0 0 3 1-14/1,16-31/1 * *", "0 0 1-3,5-7 * * *",  "0 0 3 * 1-3,5-12 *",
        "0 0 3 * * MON-WED,FRI-SUN",
    };
    static const char *const ACCEPTED[] = {
        "0 0 3 1,3-5 * *",         "0 0 3 1-14 * *", "0 0 3 16-31 * *", "0 0 3 1,2,3 * *",
        "0 0 3 * * 0,1,2,4,5,6", "0 0 3 * * SUN,MON,TUE,THU,FRI,SAT",
    };
    char text[200];
    for (size_t i = 0; i < sizeof(REFUSED) / sizeof(REFUSED[0]); i++) {
        snprintf(text, sizeof(text), "ÉCRITURE « %s » : REFUSÉE", REFUSED[i]);
        expect_text(text);
    }
    for (size_t i = 0; i < sizeof(ACCEPTED) / sizeof(ACCEPTED[0]); i++) {
        snprintf(text, sizeof(text), "ÉCRITURE « %s » : acceptée", ACCEPTED[i]);
        expect_text(text);
    }
    expect_text("OK : 20 tâches créées, 20 relues à l'identique");
}

static void test_same_revision_as_the_real_plug(void)
{
    run(true);
    // Ce que l'essai note sans le juger.
    int before, after;
    const char *line = strstr(journal, "Modification identique, compteur ");
    TEST_ASSERT_NOT_NULL(line);
    TEST_ASSERT_EQUAL_INT(2, sscanf(line, "Modification identique, compteur %d puis %d", &before, &after));
    TEST_ASSERT_EQUAL_INT(before + 1, after);
    line = strstr(journal, "Ajout refusé, compteur ");
    TEST_ASSERT_NOT_NULL(line);
    TEST_ASSERT_EQUAL_INT(2, sscanf(line, "Ajout refusé, compteur %d puis %d", &before, &after));
    TEST_ASSERT_EQUAL_INT(before, after);
    line = strstr(journal, "Tout effacer, déjà vide, compteur ");
    TEST_ASSERT_NOT_NULL(line);
    TEST_ASSERT_EQUAL_INT(2, sscanf(line, "Tout effacer, déjà vide, compteur %d puis %d", &before, &after));
    TEST_ASSERT_EQUAL_INT(before + 1, after);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_same_days_and_years_as_the_real_plug);
    RUN_TEST(test_same_revision_as_the_real_plug);
    return UNITY_END();
}
