// SPDX-License-Identifier: MPL-2.0
// La synchronisation à chaque réveil (EXE-08) : chaque résultat pour chaque sorte de réveil, après une vraie extinction.
#include "derived.h"
#include "plug_check.h"
#include "plug_commands.h"
#include "plug_scene.h"
#include "unity.h"

static sim_plug_t *const plug = &plug_scene.plugs[0];
static const action_type_t WAKES[] = {ACTION_WOKEN_BY_CLOCK, ACTION_WOKEN_BY_WHEEL};

#define EACH_WAKE(i) (size_t i = 0; i < sizeof(WAKES) / sizeof(WAKES[0]); i++)

void setUp(void)
{
    plug_scene_init();
}

void tearDown(void)
{
}

static int screens_syncing;

static void watch_screen(const char *method)
{
    (void)method;
    screens_syncing += plug_scene_view().center_text == CENTER_TEXT_SYNCING;
}

// Le contrôleur s'éteint à 8:05. Ce qui arrive ensuite à la prise, il ne le voit pas.
static void switch_off_until(int hour, int minute)
{
    plug_scene_init();
    plug_scene_go_to(8, 5);
    plug_scene_stop();
    plug_scene_go_to(hour, minute);
    plug_scene_forget_notes();
    plug_scene.exchange_count = plug_scene.correction_count = 0;
    plug_scene.on_call = watch_screen;
    screens_syncing = 0;
}

// Le réveil seul, sans attente ni geste.
static void wake_up(action_type_t cause)
{
    plug_scene_restart(cause);
    TEST_ASSERT_EQUAL_INT(1, plug_scene.exchange_count);
}

static unsigned problems(void)
{
    return app_problems(&plug_scene.state);
}

static void assert_plug_follows_program(void)
{
    plug_reading_t reading;
    plug_scene.on_call = NULL;
    TEST_ASSERT_TRUE(PLUG_SCENE_PORT.connect(&plug_scene.state.plug.address));
    TEST_ASSERT_EQUAL_INT(PLUG_DONE, plug_read(&PLUG_SCENE_PORT, &reading));
    PLUG_SCENE_PORT.disconnect();
    schedule_t expected = schedule_for_day(&plug_scene.state.program, 0);
    TEST_ASSERT_TRUE(schedule_equal(&expected, &reading.report.schedule));
}

static void test_EXE_08_plug_in_sync(void)
{
    for EACH_WAKE (i) {
        switch_off_until(9, 15); // Allumée entre-temps, comme prévu.
        wake_up(WAKES[i]);
        TEST_ASSERT_EQUAL_INT(0, plug_scene.correction_count);
        TEST_ASSERT_EQUAL_INT(0, problems());
        TEST_ASSERT_EQUAL_UINT(0, plug_scene.causes);
        if (WAKES[i] == ACTION_WOKEN_BY_CLOCK) { // L'utilisateur, lui, voit que le contrôleur lit la prise.
            TEST_ASSERT_EQUAL_INT(0, screens_syncing);
        }
    }
}

static void test_EXE_08_next_day_is_sent(void)
{
    for EACH_WAKE (i) {
        switch_off_until(8, 0); // Le lendemain.
        plug_scene.state.program.today = 0; // Rien ne vient de la mémoire d'avant l'extinction.
        wake_up(WAKES[i]);
        TEST_ASSERT_EQUAL_INT(1, plug_scene.correction_count);
        TEST_ASSERT_GREATER_THAN_INT(0, screens_syncing);
        TEST_ASSERT_EQUAL_INT(0, problems());
        assert_plug_follows_program();
    }
}

static void test_EXE_08_known_cause_is_corrected(void)
{
    for EACH_WAKE (i) {
        switch_off_until(9, 15);
        sim_plug_cut_power(plug);
        plug_scene_go_to(9, 30);
        sim_plug_restore_power(plug);
        TEST_ASSERT_FALSE(sim_plug_is_on(plug));
        wake_up(WAKES[i]);
        TEST_ASSERT_TRUE(plug_scene.causes & PLUG_POWER_CUT);
        TEST_ASSERT_TRUE(sim_plug_is_on(plug));
        TEST_ASSERT_GREATER_THAN_INT(0, screens_syncing);
        TEST_ASSERT_EQUAL_INT(0, problems());
        assert_plug_follows_program();
    }
}

static void test_EXE_08_gesture_is_accepted(void)
{
    for EACH_WAKE (i) {
        switch_off_until(9, 15);
        sim_plug_press_button(plug);
        wake_up(WAKES[i]);
        TEST_ASSERT_EQUAL_INT(0, plug_scene.correction_count);
        TEST_ASSERT_FALSE(sim_plug_is_on(plug));
        TEST_ASSERT_EQUAL_INT(0, problems());
        if (WAKES[i] == ACTION_WOKEN_BY_WHEEL) {
            TEST_ASSERT_EQUAL_INT(PLUG_LINE_OFF_BY_HAND, plug_scene_view().plug_line);
        }
    }
}

static void test_EXE_08_unknown_cause_is_reported(void)
{
    for EACH_WAKE (i) {
        switch_off_until(8, 30);
        plug_scene_intrude(0, "Switch.Set", "{\"id\":0,\"on\":true}");
        wake_up(WAKES[i]);
        TEST_ASSERT_EQUAL_INT(0, plug_scene.correction_count);
        TEST_ASSERT_TRUE(sim_plug_is_on(plug));
        TEST_ASSERT_EQUAL_INT(PROBLEM_UNEXPLAINED, problems());
    }
}

static void test_EXE_08_silent_plug_is_reported(void)
{
    for EACH_WAKE (i) {
        switch_off_until(8, 30);
        sim_plug_set_reachable(plug, false);
        wake_up(WAKES[i]);
        TEST_ASSERT_EQUAL_INT(1, plug_scene.failure_count);
        TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, plug_scene_view().band);
    }
}

static void test_EXE_08_3_a_change_starts_a_synchronisation(void)
{
    switch_off_until(8, 30);
    wake_up(ACTION_WOKEN_BY_WHEEL);
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(SEND_DELAY_MS - SECOND_MS);
    TEST_ASSERT_EQUAL_INT(1, plug_scene.exchange_count);
    plug_scene_wait(SECOND_MS);
    TEST_ASSERT_EQUAL_INT(2, plug_scene.exchange_count);
    assert_plug_follows_program();
}

static void test_EXE_08_3_retry_starts_a_synchronisation(void)
{
    switch_off_until(8, 30);
    sim_plug_set_reachable(plug, false);
    wake_up(ACTION_WOKEN_BY_WHEEL);
    sim_plug_set_reachable(plug, true);
    plug_scene_order(BUTTON_RETRY);
    TEST_ASSERT_EQUAL_INT(2, plug_scene.exchange_count);
    TEST_ASSERT_TRUE(plug_scene.state.plug.reached);
    assert_plug_follows_program();
}

// Une extinction n'oublie pas qu'on vient d'essayer de lire le serveur : le WiFi viderait la batterie.
static void test_PLG_05_server_tries_survive_an_extinction(void)
{
    plug_scene.server_answers = false;
    plug_scene.flash.verified_at = plug_scene.flash.tried_at = plug_scene_utc() - 30 * 3600;
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(1, plug_scene.server_count);
    plug_scene_stop();
    plug_scene_wait(50 * MINUTE_MS);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(1, plug_scene.server_count);
    plug_scene_stop();
    plug_scene_wait(11 * MINUTE_MS);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(2, plug_scene.server_count);
}

// Réglages illisibles (AFF-04) : la prise garde ses tâches tant qu'on ne l'a pas remise en service.
static void test_PLG_05_nothing_is_sent_while_the_settings_are_lost(void)
{
    plug_address_t address = plug_scene.state.plug.address;
    plug_scene_stop();
    plug_scene.flash = (app_saved_t){.settings_lost = true};
    plug_scene.exchange_count = 0;
    int calls = plug->call_count, jobs = sim_plug_job_count(plug);
    // Le programme à relire n'est pas vide : la scène passe par le texte enregistré, qui le refuserait.
    plug_scene.flash.program = program_new();
    plug_scene_restart(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_EQUAL_INT(BLOCKED_LOST, app_blocked(&plug_scene.state));
    TEST_ASSERT_EQUAL_INT(BAND_LOST, plug_scene_view().band);
    plug_scene_order(BUTTON_TURN_ON);
    plug_scene_go_to(7, 30); // Félix est actif, tous les jours.
    TEST_ASSERT_FALSE(sim_plug_is_on(plug));
    TEST_ASSERT_EQUAL_INT(calls, plug->call_count);
    TEST_ASSERT_EQUAL_INT(jobs, sim_plug_job_count(plug));

    // Une extinction ne le fait pas oublier.
    plug_scene_stop();
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(BLOCKED_LOST, app_blocked(&plug_scene.state));

    plug_scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = MODE_PROVISIONING});
    plug_scene_do((action_t){.type = ACTION_PLUG_PROVISIONED, .plug = address});
    plug_scene_do_type(ACTION_MODE_ENDED);
    TEST_ASSERT_EQUAL_INT(BLOCKED_NOT, app_blocked(&plug_scene.state));
    assert_plug_follows_program();
    plug_scene_stop();
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(BLOCKED_NOT, app_blocked(&plug_scene.state));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_EXE_08_plug_in_sync);
    RUN_TEST(test_EXE_08_next_day_is_sent);
    RUN_TEST(test_EXE_08_known_cause_is_corrected);
    RUN_TEST(test_EXE_08_gesture_is_accepted);
    RUN_TEST(test_EXE_08_unknown_cause_is_reported);
    RUN_TEST(test_EXE_08_silent_plug_is_reported);
    RUN_TEST(test_EXE_08_3_a_change_starts_a_synchronisation);
    RUN_TEST(test_EXE_08_3_retry_starts_a_synchronisation);
    RUN_TEST(test_PLG_05_server_tries_survive_an_extinction);
    RUN_TEST(test_PLG_05_nothing_is_sent_while_the_settings_are_lost);
    return UNITY_END();
}
