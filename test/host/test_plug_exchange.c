// SPDX-License-Identifier: MPL-2.0
// Les échanges avec la prise : la vraie logique, le vrai échange, et la prise simulée. Les deux horloges, la liaison et le
// courant tombent en panne à tour de rôle.
#include <stdio.h>
#include <string.h>

#include "derived.h"
#include "local_time.h"
#include "plug_check.h"
#include "plug_commands.h"
#include "plug_scene.h"
#include "random_runs.h"
#include "unity.h"

static sim_plug_t *const plug = &plug_scene.plugs[0];

void setUp(void)
{
    plug_scene_init();
}

void tearDown(void)
{
}

static bool is_on(void)
{
    return sim_plug_is_on(plug);
}

static int noted(journal_kind_t kind)
{
    return plug_scene.noted[kind];
}

static unsigned problems(void)
{
    return app_problems(&plug_scene.state);
}

// Un changement de la sortie à cette heure de Paris, à une minute près (EXE-02).
static void assert_change(int index, int day, int hour, int minute, bool on)
{
    sim_plug_change_t change = sim_plug_change(plug, index);
    int64_t expected = sim_paris_ms(2027, 1, day, hour, minute, 0);
    TEST_ASSERT_EQUAL_INT(on, change.on);
    TEST_ASSERT_INT64_WITHIN(60000, expected, change.at_ms);
}

static void assert_planned_day(int first, int day)
{
    assert_change(first, day, 9, 0, true);
    assert_change(first + 1, day, 11, 0, false);
    assert_change(first + 2, day, 18, 0, true);
    assert_change(first + 3, day, 19, 0, false);
}

// La prise contient exactement la programmation de ce jour du programme.
static void assert_contains(int day)
{
    plug_reading_t reading;
    TEST_ASSERT_TRUE(PLUG_SCENE_PORT.connect(&plug_scene.state.plug.address));
    TEST_ASSERT_EQUAL_INT(PLUG_DONE, plug_read(&PLUG_SCENE_PORT, &reading));
    PLUG_SCENE_PORT.disconnect();
    schedule_t expected = schedule_for_day(&plug_scene.state.program, day);
    TEST_ASSERT_FALSE(reading.report.foreign_tasks);
    TEST_ASSERT_TRUE(schedule_equal(&expected, &reading.report.schedule));
}

static void cut_power(int minutes)
{
    sim_plug_cut_power(plug);
    plug_scene_wait(minutes * MINUTE_MS);
    sim_plug_restore_power(plug);
}

// Sans contrôleur ----------------------------------------------------------------------------------------

static void test_EXE_01_plug_runs_alone_for_24_hours(void)
{
    int connections = plug->connection_count;
    plug_scene_stop();
    plug_scene_wait(24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(connections, plug->connection_count);
    TEST_ASSERT_EQUAL_INT(4, sim_plug_change_count(plug));
    assert_planned_day(0, 13);
}

static void test_EXE_03_1_plug_repeats_the_same_day(void)
{
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    plug_scene_stop();
    plug_scene_wait(3 * 24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(18, sim_plug_change_count(plug));
    for (int day = 0; day < 3; day++) {
        assert_change(6 * day, 13 + day, 9, 0, true);
        assert_change(6 * day + 1, 13 + day, 11, 0, false);
        assert_change(6 * day + 2, 13 + day, 12, 0, true);
        assert_change(6 * day + 3, 13 + day, 14, 0, false);
        assert_change(6 * day + 4, 13 + day, 18, 0, true);
        assert_change(6 * day + 5, 13 + day, 19, 0, false);
    }
}

static void test_EXE_03_2_nothing_remains_of_the_old_day(void)
{
    plug_scene_toggle(MUSIQUE); // Aujourd'hui seulement.
    plug_scene_go_to(7, 0);
    TEST_ASSERT_EQUAL_INT(2, sim_plug_change_count(plug));
    plug_scene_go_to(23, 0);
    TEST_ASSERT_EQUAL_INT(6, sim_plug_change_count(plug));
    assert_planned_day(2, 14);
}

// Un mois d'usage : la prise dérive de 20 secondes par jour, et le contrôleur de 10 dans l'autre sens.
static void test_HOR_01_thirty_days_without_any_setting(void)
{
    sim_plug_set_drift(plug, 20000);
    for (int day = 0; day < 30; day++) {
        sim_plug_clear_changes(plug);
        for (int hour = 0; hour < 24; hour++) {
            plug_scene.shift_ms -= 417;
            plug_scene_wait(60 * MINUTE_MS);
            TEST_ASSERT_INT64_WITHIN(60000, 0, plug_scene.shift_ms);
        }
        // Un départ à 8:01 : les quatre changements du jour, toujours les mêmes.
        bool chosen = day < DAY_COUNT;
        TEST_ASSERT_EQUAL_INT(chosen ? 4 : 0, sim_plug_change_count(plug));
        for (int i = 0; chosen && i < 4; i++) {
            static const int HOURS[] = {9, 11, 18, 19};
            assert_change(i, 13 + day, HOURS[i], 0, i % 2 == 0);
        }
    }
    TEST_ASSERT_EQUAL_INT(0, problems());
}

// La commande manuelle ---------------------------------------------------------------------------------

static void test_EXE_05_1_turned_on_for_an_hour(void)
{
    plug_scene_go_to(13, 0);
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(is_on());
    TEST_ASSERT_EQUAL_INT(CENTER_TEXT_PLUG_ON, plug_scene_view().center_text);
    plug_scene_stop();
    plug_scene_go_to(13, 59);
    TEST_ASSERT_TRUE(is_on());
    plug_scene_go_to(14, 1);
    TEST_ASSERT_FALSE(is_on());
    assert_contains(0);
}

static void test_EXE_05_2_turned_on_just_before_a_slot(void)
{
    plug_scene_go_to(17, 30);
    sim_plug_clear_changes(plug);
    plug_scene_order(BUTTON_TURN_ON);
    plug_scene_go_to(23, 0);
    TEST_ASSERT_EQUAL_INT(2, sim_plug_change_count(plug));
    assert_change(0, 13, 17, 30, true);
    assert_change(1, 13, 19, 0, false);
}

static void test_EXE_05_3_turned_on_then_off(void)
{
    plug_scene_go_to(13, 0);
    plug_scene_order(BUTTON_TURN_ON);
    plug_scene_go_to(13, 20);
    plug_scene_order(BUTTON_TURN_OFF);
    TEST_ASSERT_FALSE(is_on());
    sim_plug_clear_changes(plug);
    plug_scene_go_to(23, 0);
    TEST_ASSERT_EQUAL_INT(2, sim_plug_change_count(plug));
    assert_change(0, 13, 18, 0, true);
}

static void test_EXE_05_4_turned_off_during_a_slot(void)
{
    plug_scene_go_to(9, 15);
    plug_scene_order(BUTTON_TURN_OFF);
    TEST_ASSERT_FALSE(is_on());
    sim_plug_clear_changes(plug);
    plug_scene_go_to(23, 0);
    TEST_ASSERT_EQUAL_INT(2, sim_plug_change_count(plug));
    assert_change(0, 13, 18, 0, true);
}

static void test_EXE_05_5_turned_off_then_back_on(void)
{
    plug_scene_go_to(9, 15);
    plug_scene_order(BUTTON_TURN_OFF);
    plug_scene_go_to(9, 20);
    plug_scene_order(BUTTON_TURN_BACK_ON);
    TEST_ASSERT_TRUE(is_on());
    plug_scene_stop();
    sim_plug_clear_changes(plug);
    plug_scene_go_to(17, 0);
    TEST_ASSERT_EQUAL_INT(1, sim_plug_change_count(plug));
    assert_change(0, 13, 11, 0, false);
}

// La plage en cours ------------------------------------------------------------------------------------

static void test_running_slot_choosing_it_turns_the_plug_on(void)
{
    plug_scene_go_to(12, 30);
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    TEST_ASSERT_TRUE(is_on());
    assert_contains(0);
    plug_scene_stop();
    plug_scene_go_to(13, 58);
    TEST_ASSERT_TRUE(is_on());
    plug_scene_go_to(14, 1);
    TEST_ASSERT_FALSE(is_on());
}

static void test_running_slot_removing_it_turns_the_plug_off(void)
{
    plug_scene_go_to(18, 30);
    plug_scene_toggle(MUSIQUE);
    plug_scene_wait(MINUTE_MS);
    TEST_ASSERT_FALSE(is_on());
}

static void test_running_slot_shortening_it(void)
{
    plug_scene_go_to(9, 15);
    plug_scene_toggle(GLACIER);
    plug_scene_wait(MINUTE_MS);
    TEST_ASSERT_TRUE(is_on());
    plug_scene_stop();
    plug_scene_go_to(10, 1);
    TEST_ASSERT_FALSE(is_on());
}

// Un changement sans effet immédiat respecte le geste.
static void test_running_slot_another_change_respects_a_gesture(void)
{
    plug_scene_go_to(9, 15);
    plug_scene_order(BUTTON_TURN_OFF);
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    assert_contains(0);
    TEST_ASSERT_FALSE(is_on());
}

// L'écran et la prise ----------------------------------------------------------------------------------

static void test_AFF_03_1_plug_in_sync(void)
{
    int corrections = plug_scene.correction_count;
    plug_scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_EQUAL_INT(0, plug_scene_view().band);
    plug_scene_go_to(17, 0);
    TEST_ASSERT_EQUAL_INT(corrections, plug_scene.correction_count);
    TEST_ASSERT_EQUAL_INT(0, plug_scene.causes);
    TEST_ASSERT_GREATER_THAN_INT(15, noted(JOURNAL_SYNC));
    TEST_ASSERT_EQUAL_INT(0, noted(JOURNAL_SENDING) + noted(JOURNAL_ORDER));
    assert_contains(plug_scene_view().shown_day);
}

static int wrong_screens;

static void watch_screen(const char *method)
{
    view_t view = plug_scene_view();
    if (strcmp(method, "Schedule.Create") == 0 || strcmp(method, "Schedule.Delete") == 0) {
        wrong_screens += view.center_text != CENTER_TEXT_SYNCING;
    }
    wrong_screens += view.center_text == CENTER_TEXT_SAVED;
}

static void test_AFF_03_2_success_comes_after_reading_back(void)
{
    wrong_screens = 0;
    plug_scene_toggle(OBJECTIF);
    plug_scene.on_call = watch_screen;
    plug_scene_wait(SEND_DELAY_MS);
    TEST_ASSERT_EQUAL_INT(0, wrong_screens);
    TEST_ASSERT_EQUAL_INT(CENTER_TEXT_SAVED, plug_scene_view().center_text);
    assert_contains(0);
}

static void test_AFF_03_3_gesture_on_the_plug_is_accepted(void)
{
    plug_scene_go_to(9, 15);
    sim_plug_press_button(plug);
    plug_scene_go_to(10, 15);
    TEST_ASSERT_FALSE(is_on());
    TEST_ASSERT_EQUAL_INT(0, problems());
    plug_scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_OFF_BY_HAND, plug_scene_view().plug_line);
}

static void test_AFF_03_4_silent_plug_is_a_problem(void)
{
    sim_plug_set_reachable(plug, false);
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, plug_scene_view().band);
    TEST_ASSERT_EQUAL_INT(1, noted(JOURNAL_UNREACHABLE));
    sim_plug_set_reachable(plug, true);
    plug_scene_go_to(9, 15);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, plug_scene_view().band);
}

static void test_AFF_03_5_next_day_shows_once_sent(void)
{
    plug_scene_go_to(18, 55);
    sim_plug_set_reachable(plug, false);
    plug_scene_go_to(20, 0);
    TEST_ASSERT_EQUAL_INT(0, plug_scene_view().shown_day);
    TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, plug_scene_view().band);
    sim_plug_set_reachable(plug, true);
    plug_scene_go_to(21, 0);
    TEST_ASSERT_EQUAL_INT(1, plug_scene_view().shown_day);
    assert_contains(1);
}

// État inexpliqué --------------------------------------------------------------------------------------

#define FOREIGN_TASK                                                                                                  \
    "{\"enable\":true,\"timespec\":\"0 0 15 * * *\",\"calls\":[{\"method\":\"Switch.Set\",\"params\":{\"id\":0,\"on\":true}}]}"

static void test_EXE_06_1_foreign_task_is_reported_not_corrected(void)
{
    plug_scene_intrude(0, "Schedule.Create", FOREIGN_TASK);
    int corrections = plug_scene.correction_count, jobs = sim_plug_job_count(plug);
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT(PROBLEM_UNEXPLAINED, problems());
    TEST_ASSERT_TRUE(plug_scene.causes & PLUG_SCHEDULE_CHANGED);
    TEST_ASSERT_EQUAL_INT(corrections, plug_scene.correction_count);
    TEST_ASSERT_EQUAL_INT(jobs, sim_plug_job_count(plug));
}

static void test_EXE_06_2_output_changed_by_someone_else(void)
{
    plug_scene_intrude(0, "Switch.Set", "{\"id\":0,\"on\":true}");
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT(PROBLEM_UNEXPLAINED, problems());
    TEST_ASSERT_TRUE(is_on());
}

static void test_EXE_06_4_interrupted_send_resumes(void)
{
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(SEND_DELAY_MS - SECOND_MS);
    sim_plug_cut_link_after(plug, 4, SIM_PLUG_LOSE_ANSWER);
    plug_scene_wait(MINUTE_MS);
    assert_contains(0);
    TEST_ASSERT_TRUE(plug_scene.causes & PLUG_SEND_INTERRUPTED);
    TEST_ASSERT_FALSE(plug_scene.causes & PLUG_SCHEDULE_CHANGED);
    TEST_ASSERT_EQUAL_INT(0, problems());
}

static void test_EXE_06_5_three_days_without_controller(void)
{
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    plug_scene_stop();
    plug_scene_wait(3 * 24 * 60 * MINUTE_MS);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_TRUE(plug_scene.causes & PLUG_LATE);
    TEST_ASSERT_EQUAL_INT(0, problems());
    assert_contains(0);
}

static void test_EXE_06_8_next_day_is_still_sent(void)
{
    plug_scene_go_to(17, 50);
    plug_scene_intrude(0, "Schedule.Create", FOREIGN_TASK);
    plug_scene_go_to(18, 45);
    TEST_ASSERT_EQUAL_INT(PROBLEM_UNEXPLAINED, problems());
    plug_scene_go_to(20, 0);
    assert_contains(1);
    TEST_ASSERT_EQUAL_INT(0, problems());
}

static void test_EXE_06_8_order_still_works(void)
{
    plug_scene_intrude(0, "Schedule.Create", FOREIGN_TASK);
    plug_scene_go_to(8, 40);
    int jobs = sim_plug_job_count(plug);
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(is_on());
    TEST_ASSERT_EQUAL_INT(jobs, sim_plug_job_count(plug));
}

static void test_EXE_06_9_retry_sends_everything(void)
{
    plug_scene_intrude(0, "Schedule.Create", FOREIGN_TASK);
    plug_scene_intrude(0, "Switch.Set", "{\"id\":0,\"on\":true}");
    plug_scene_go_to(8, 40);
    plug_scene_order(BUTTON_RETRY);
    assert_contains(0);
    TEST_ASSERT_FALSE(is_on());
    TEST_ASSERT_EQUAL_INT(0, problems());
}

static void test_EXE_06_9_plug_full_of_foreign_tasks(void)
{
    while (sim_plug_job_count(plug) < SIM_PLUG_JOBS) {
        plug_scene_intrude(0, "Schedule.Create", FOREIGN_TASK);
    }
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    assert_contains(0);
}

// Coupure de courant ------------------------------------------------------------------------------------

static void test_EXE_07_1_power_cut_during_a_slot(void)
{
    plug_scene_go_to(9, 30);
    cut_power(10);
    TEST_ASSERT_FALSE(is_on());
    plug_scene_go_to(10, 10);
    TEST_ASSERT_TRUE(is_on());
    TEST_ASSERT_TRUE(plug_scene.causes & PLUG_POWER_CUT);
    plug_scene_stop();
    plug_scene_go_to(10, 59);
    TEST_ASSERT_TRUE(is_on());
    plug_scene_go_to(11, 1);
    TEST_ASSERT_FALSE(is_on());
}

static void test_EXE_07_1_user_wakes_the_controller(void)
{
    plug_scene_go_to(9, 30);
    cut_power(2);
    plug_scene_wait(MINUTE_MS);
    plug_scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_TRUE(is_on());
}

static void test_EXE_07_2_power_cut_before_a_slot(void)
{
    cut_power(10);
    plug_scene_go_to(9, 1);
    TEST_ASSERT_TRUE(is_on());
}

static void test_EXE_07_3_button_before_the_cut(void)
{
    plug_scene_go_to(9, 5);
    sim_plug_press_button(plug);
    plug_scene_go_to(9, 40);
    cut_power(10);
    plug_scene_go_to(10, 50);
    TEST_ASSERT_FALSE(is_on());
    TEST_ASSERT_EQUAL_INT(0, problems());
    plug_scene_go_to(18, 1);
    TEST_ASSERT_TRUE(is_on());
}

static void test_EXE_07_4_no_task_runs_without_time(void)
{
    plug_scene_stop();
    cut_power(10);
    sim_plug_clear_changes(plug);
    plug_scene_wait(10 * 24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(0, sim_plug_change_count(plug));
}

static void test_EXE_07_5_power_cut_is_not_a_problem(void)
{
    cut_power(10);
    plug_scene_go_to(9, 15);
    TEST_ASSERT_TRUE(sim_plug_knows_time(plug));
    TEST_ASSERT_EQUAL_INT(0, problems());
    TEST_ASSERT_EQUAL_INT(BAND_NONE, plug_scene_view().band);
}

// Les horloges -----------------------------------------------------------------------------------------

static void shift_plug_clock(int seconds)
{
    char params[64];
    snprintf(params, sizeof(params), "{\"unixtime\":%lld}", (long long)(sim_plug_ms(plug) / 1000 + seconds));
    plug_scene_intrude(0, "Sys.SetTime", params);
}

static void test_HOR_01_1_wrong_plug_clock_is_corrected(void)
{
    shift_plug_clock(300);
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT(1, plug_scene.server_count);
    TEST_ASSERT_INT64_WITHIN(2000, sim_clock_ms(&plug_scene.clock), sim_plug_ms(plug));
    TEST_ASSERT_EQUAL_INT(0, problems());
}

static void test_HOR_01_1_wrong_controller_clock_is_corrected(void)
{
    plug_scene.shift_ms = -300000;
    int64_t set = plug->set_ms;
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT(0, plug_scene.shift_ms);
    TEST_ASSERT_EQUAL_INT64(set, plug->set_ms);
    TEST_ASSERT_EQUAL_INT(1, noted(JOURNAL_CLOCK));
}

static void test_HOR_01_2_silent_server_changes_nothing(void)
{
    plug_scene.server_answers = false;
    shift_plug_clock(300);
    int64_t set = plug->set_ms;
    plug_scene_go_to(8, 40);
    TEST_ASSERT_EQUAL_INT64(set, plug->set_ms);
    TEST_ASSERT_TRUE(problems() & PROBLEM_CLOCK);
    TEST_ASSERT_EQUAL_INT(0, noted(JOURNAL_ORDER));
}

// Un mot de passe changé : l'écran finit par dire que l'heure n'est pas vérifiée, et le journal dit pourquoi.
static void test_JRN_01_2_the_journal_says_why_the_time_was_not_read(void)
{
    const struct {
        network_result_t result;
        const char *cause;
    } failures[] = {
        {NETWORK_NOT_SET, "aucun réseau"}, {NETWORK_NOT_FOUND, "introuvable"},  {NETWORK_REFUSED, "mot de passe"},
        {NETWORK_NOT_JOINED, "réseau WiFi ne répond pas"}, {NETWORK_SERVER_SILENT, "serveur de temps"}, {NETWORK_FAILED, "interne"},
    };
    plug_scene.server_answers = false;
    for (size_t i = 0; i < sizeof(failures) / sizeof(*failures); i++) {
        plug_scene.server_failure = failures[i].result;
        int count = noted(JOURNAL_ERROR);
        plug_scene_order(BUTTON_RETRY);
        plug_scene_wait(MINUTE_MS);
        TEST_ASSERT_EQUAL_INT(count + 1, noted(JOURNAL_ERROR));
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(plug_scene.error, failures[i].cause), plug_scene.error);
    }
    plug_scene_wait(25 * 60 * MINUTE_MS);
    TEST_ASSERT_TRUE(problems() & PROBLEM_CLOCK);
}

static void test_HOR_01_2_silent_server_still_sends(void)
{
    plug_scene.server_answers = false;
    shift_plug_clock(300);
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    assert_contains(0);
}

static void test_HOR_01_3_plug_takes_even_an_unverified_time(void)
{
    plug_scene.server_answers = false;
    cut_power(2);
    plug_scene_go_to(8, 40);
    TEST_ASSERT_TRUE(sim_plug_knows_time(plug));
}

// 14:00 à 15:00, la veille et le jour du changement.
static void run_time_change(int month, int day)
{
    int64_t start = sim_paris_ms(2027, month, day - 1, 8, 0, 0);
    plug_scene_wait(start - sim_clock_ms(&plug_scene.clock));
    program_t *program = &plug_scene.state.program;
    slot_set_span(program, OBJECTIF, (span_t){AT(14, 0), AT(15, 0)});
    slot_set_active(program, OBJECTIF, 0, true);
    slot_set_active(program, OBJECTIF, 1, true);
    plug_scene_order(BUTTON_RETRY);
    plug_scene_wait(MINUTE_MS);
    sim_plug_clear_changes(plug);
    plug_scene_wait(36 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(4, sim_plug_change_count(plug));
    for (int i = 0; i < 4; i++) {
        int64_t expected = sim_paris_ms(2027, month, day - 1 + i / 2, 14 + i % 2, 0, 0);
        TEST_ASSERT_INT64_WITHIN(60000, expected, sim_plug_change(plug, i).at_ms);
    }
    TEST_ASSERT_EQUAL_INT(0, problems());
}

static void test_HOR_02_summer_time(void)
{
    run_time_change(3, 28);
}

static void test_HOR_02_winter_time(void)
{
    run_time_change(10, 31);
}

static void test_unknown_time_without_server(void)
{
    plug_scene_stop();
    plug_scene.server_answers = plug_scene.clock_known = false;
    plug_scene.shift_ms = -sim_clock_ms(&plug_scene.clock);
    int connections = plug->connection_count;
    plug_scene_restart(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_EQUAL_INT(connections, plug->connection_count);
    TEST_ASSERT_EQUAL_INT(BAND_NO_TIME, plug_scene_view().band);
}

// L'échange apprend la date après avoir reçu le programme : il doit quand même envoyer le bon jour.
static void test_time_found_during_the_exchange(void)
{
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    plug_scene_stop();
    plug_scene_wait(2 * 24 * 60 * MINUTE_MS);
    plug_scene.clock_known = false;
    plug_scene.shift_ms = -sim_clock_ms(&plug_scene.clock);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_TRUE(plug_scene.state.clock.known);
    assert_contains(0);
    TEST_ASSERT_EQUAL_INT(0, problems());
    TEST_ASSERT_EQUAL_INT(plug_scene.state.program.today, plug_scene.state.plug.record.date);
}

// Le même départ, avec un geste : Musique n'est active que demain. Si seul un des deux programmes changeait de jour, l'échange
// croirait que l'utilisateur vient de la choisir, et rallumerait la prise.
static void test_time_found_during_the_exchange_keeps_a_gesture(void)
{
    plug_scene_toggle(MUSIQUE);
    plug_scene_wait(MINUTE_MS);
    plug_scene_stop();
    plug_scene_go_to(18, 10);
    plug_scene_wait(24 * 60 * MINUTE_MS);
    plug_scene_intrude(0, "Switch.Set", "{\"id\":0,\"on\":true}");
    sim_plug_press_button(plug);
    plug_scene.clock_known = false;
    plug_scene.shift_ms = -sim_clock_ms(&plug_scene.clock);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    assert_contains(0);
    TEST_ASSERT_FALSE(is_on());
}

// Sécurité du WiFi -------------------------------------------------------------------------------------

static void test_SEC_01_wifi_stays_off_after_a_power_cut(void)
{
    TEST_ASSERT_FALSE(plug->ap_enabled || plug->sta_enabled);
    cut_power(5);
    plug_scene_go_to(9, 15);
    TEST_ASSERT_FALSE(plug->ap_enabled || plug->sta_enabled);
}

// Dix secondes sur le bouton effacent tout.
static void reset_plug(void)
{
    sim_plug_init(plug, &plug_scene.clock);
}

static void test_SEC_01_wifi_is_cut_again_after_a_factory_reset(void)
{
    reset_plug();
    plug_scene_go_to(8, 40);
    // Une prise vide est un état inexpliqué : « Réessayer » la remet en service.
    TEST_ASSERT_TRUE(problems() & PROBLEM_UNEXPLAINED);
    plug_scene_order(BUTTON_RETRY);
    TEST_ASSERT_FALSE(plug->ap_enabled);
    TEST_ASSERT_TRUE(plug->paris);
    assert_contains(0);
}

// Les pannes de liaison --------------------------------------------------------------------------------

// Coupe après chaque message possible, des deux façons : l'échange reprend, et la prise s'éteindrait toujours seule.
static void test_link_cut_at_every_message(void)
{
    for (int loss = SIM_PLUG_LOSE_REQUEST; loss <= SIM_PLUG_LOSE_ANSWER; loss++) {
        for (int calls = 0; calls < 20; calls++) {
            plug_scene_init();
            plug_scene_go_to(12, 30);
            plug_scene_toggle(OBJECTIF);
            plug_scene_toggle(MUSIQUE);
            sim_plug_cut_link_after(plug, calls, loss);
            plug_scene_wait(MINUTE_MS);
            TEST_ASSERT_TRUE(is_on());
            TEST_ASSERT_EQUAL_INT(0, problems());
            TEST_ASSERT_EQUAL_INT(0, plug_scene.failure_count);
            plug->calls_before_cut = -1;
            assert_contains(0);
        }
    }
}

static void test_link_lost_then_controller_stopped(void)
{
    for (int calls = 0; calls < 16; calls++) {
        plug_scene_init();
        plug_scene_toggle(OBJECTIF);
        plug_scene_toggle(TIGRE);
        sim_plug_cut_link_after(plug, calls, SIM_PLUG_LOSE_ANSWER);
        plug_scene_wait(SEND_DELAY_MS + SECOND_MS);
        plug_scene_stop();
        plug_scene_wait(5 * 60 * MINUTE_MS);
        plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
        plug->calls_before_cut = -1;
        assert_contains(0);
        TEST_ASSERT_EQUAL_INT(0, problems());
    }
}

static int calls_made;

static void count_calls(const char *method)
{
    (void)method;
    calls_made++;
}

// Une prise très lente : la boucle renonce, et l'échange s'arrête de lui-même.
static void test_slow_exchange_is_abandoned(void)
{
    plug_scene_toggle(OBJECTIF);
    plug->call_ms = 30000;
    plug_scene.on_call = count_calls;
    calls_made = 0;
    plug_scene_wait(SEND_DELAY_MS);
    TEST_ASSERT_LESS_OR_EQUAL_INT(5, calls_made); // Le dernier n'est pas parti.
    TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, plug_scene_view().band);
    plug->call_ms = SIM_PLUG_REAL_CALL_MS;
    plug_scene_go_to(9, 1);
    assert_contains(0);
}

// Au hasard --------------------------------------------------------------------------------------------

static void one_random_day(random_t *random)
{
    plug_scene_init();
    plug_scene.check_safety = false; // Vérifié une fois par étape, sinon le test est trop long.
    sim_plug_set_drift(plug, random_between(random, -20000, 20000));
    for (int step = 0; step < 25; step++) {
        switch (random_between(random, 0, 8)) {
        case 0:
        case 1:
            plug_scene_toggle(random_between(random, TIGRE, OBJECTIF));
            break;
        case 2: {
            static const button_t BUTTONS[] = {BUTTON_TURN_ON, BUTTON_TURN_OFF, BUTTON_TURN_BACK_ON, BUTTON_RETRY};
            plug_scene_order(BUTTONS[random_between(random, 0, 3)]);
            break;
        }
        case 3:
            sim_plug_cut_link_after(plug, random_between(random, 0, 12), random_between(random, 0, 1));
            break;
        case 4:
            cut_power(random_between(random, 1, 40));
            break;
        case 5:
            sim_plug_set_reachable(plug, !plug->reachable);
            break;
        case 6:
            plug_scene.server_answers = !plug_scene.server_answers;
            break;
        case 7:
            plug_scene_stop();
            plug_scene_wait(random_between(random, 1, 1500) * MINUTE_MS);
            plug_scene_restart(random_chance(random, 50) ? ACTION_WOKEN_BY_CLOCK : ACTION_WOKEN_BY_WHEEL);
            break;
        case 8:
            break;
        }
        plug_scene_wait(random_between(random, 0, 120) * MINUTE_MS + random_between(random, 0, 59) * SECOND_MS);
        TEST_ASSERT_TRUE(sim_plug_goes_off_within(plug, 49));
        TEST_ASSERT_FALSE(plug->ap_enabled);
        // Toute la journée est expliquée : ce n'est que lui, le courant et la liaison.
        TEST_ASSERT_FALSE_MESSAGE(problems() & PROBLEM_UNEXPLAINED, "Inexpliqué à tort");
    }
    // Tout revient : deux heures plus tard, le temps de relire le serveur, la prise est conforme.
    plug->calls_before_cut = -1;
    sim_plug_set_reachable(plug, true);
    plug_scene.server_answers = true;
    plug_scene_wait(121 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(0, problems());
    TEST_ASSERT_TRUE(plug_scene.state.plug.reached);
    plug_result_t result = plug_result(plug_scene.state.plug.causes);
    TEST_ASSERT_TRUE(result == PLUG_IN_SYNC || result == PLUG_ACCEPTED);
}

static void test_random_days(void)
{
    random_runs(300, one_random_day);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_EXE_01_plug_runs_alone_for_24_hours);
    RUN_TEST(test_EXE_03_1_plug_repeats_the_same_day);
    RUN_TEST(test_EXE_03_2_nothing_remains_of_the_old_day);
    RUN_TEST(test_HOR_01_thirty_days_without_any_setting);
    RUN_TEST(test_EXE_05_1_turned_on_for_an_hour);
    RUN_TEST(test_EXE_05_2_turned_on_just_before_a_slot);
    RUN_TEST(test_EXE_05_3_turned_on_then_off);
    RUN_TEST(test_EXE_05_4_turned_off_during_a_slot);
    RUN_TEST(test_EXE_05_5_turned_off_then_back_on);
    RUN_TEST(test_running_slot_choosing_it_turns_the_plug_on);
    RUN_TEST(test_running_slot_removing_it_turns_the_plug_off);
    RUN_TEST(test_running_slot_shortening_it);
    RUN_TEST(test_running_slot_another_change_respects_a_gesture);
    RUN_TEST(test_AFF_03_1_plug_in_sync);
    RUN_TEST(test_AFF_03_2_success_comes_after_reading_back);
    RUN_TEST(test_AFF_03_3_gesture_on_the_plug_is_accepted);
    RUN_TEST(test_AFF_03_4_silent_plug_is_a_problem);
    RUN_TEST(test_AFF_03_5_next_day_shows_once_sent);
    RUN_TEST(test_EXE_06_1_foreign_task_is_reported_not_corrected);
    RUN_TEST(test_EXE_06_2_output_changed_by_someone_else);
    RUN_TEST(test_EXE_06_4_interrupted_send_resumes);
    RUN_TEST(test_EXE_06_5_three_days_without_controller);
    RUN_TEST(test_EXE_06_8_next_day_is_still_sent);
    RUN_TEST(test_EXE_06_8_order_still_works);
    RUN_TEST(test_EXE_06_9_retry_sends_everything);
    RUN_TEST(test_EXE_06_9_plug_full_of_foreign_tasks);
    RUN_TEST(test_EXE_07_1_power_cut_during_a_slot);
    RUN_TEST(test_EXE_07_1_user_wakes_the_controller);
    RUN_TEST(test_EXE_07_2_power_cut_before_a_slot);
    RUN_TEST(test_EXE_07_3_button_before_the_cut);
    RUN_TEST(test_EXE_07_4_no_task_runs_without_time);
    RUN_TEST(test_EXE_07_5_power_cut_is_not_a_problem);
    RUN_TEST(test_HOR_01_1_wrong_plug_clock_is_corrected);
    RUN_TEST(test_HOR_01_1_wrong_controller_clock_is_corrected);
    RUN_TEST(test_HOR_01_2_silent_server_changes_nothing);
    RUN_TEST(test_JRN_01_2_the_journal_says_why_the_time_was_not_read);
    RUN_TEST(test_HOR_01_2_silent_server_still_sends);
    RUN_TEST(test_HOR_01_3_plug_takes_even_an_unverified_time);
    RUN_TEST(test_HOR_02_summer_time);
    RUN_TEST(test_HOR_02_winter_time);
    RUN_TEST(test_unknown_time_without_server);
    RUN_TEST(test_time_found_during_the_exchange);
    RUN_TEST(test_time_found_during_the_exchange_keeps_a_gesture);
    RUN_TEST(test_SEC_01_wifi_stays_off_after_a_power_cut);
    RUN_TEST(test_SEC_01_wifi_is_cut_again_after_a_factory_reset);
    RUN_TEST(test_link_cut_at_every_message);
    RUN_TEST(test_link_lost_then_controller_stopped);
    RUN_TEST(test_slow_exchange_is_abandoned);
    RUN_TEST(test_random_days);
    return UNITY_END();
}
