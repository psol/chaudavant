// SPDX-License-Identifier: MPL-2.0
// Comparaison de la prise et du programme : causes d'une différence et suite à donner.
#include "plug_check.h"
#include "local_time.h"
#include "sim_clock.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))

static program_t program;
static plug_record_t record;
static plug_report_t report;
static int64_t utc;

// Va à une heure du mercredi 13 janvier 2027, ou d'un autre jour. La prise reste à l'heure.
static void go_to(int day, int hour, int minute, int second)
{
    utc = sim_paris_ms(2027, 1, day, hour, minute, second) / 1000;
    report.time = utc;
    program_set_today(&program, local_from_utc(utc).date);
}

// Plages de tous les jours : 9:00–11:00 et 18:00–19:00. Mercredi, il est 12:00 et la prise est conforme.
void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    program = (program_t){0};
    record = (plug_record_t){0};
    report = (plug_report_t){.has_time = true, .source = PLUG_SOURCE_TASK, .revision = 40};
    slot_add(&program, "Tigre", (span_t){AT(9, 0), AT(11, 0)});
    slot_add(&program, "Musique", (span_t){AT(18, 0), AT(19, 0)});
    go_to(13, 12, 0, 0);
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(&program, 0, day, true);
        slot_set_active(&program, 1, day, true);
    }
    plug_record_sent(&record, &program, 0, 40);
    report.schedule = record.schedule;
}

void tearDown(void)
{
}

static void assert_causes(unsigned expected, plug_result_t result)
{
    unsigned causes = plug_check(&program, &record, utc, &report);
    TEST_ASSERT_EQUAL_HEX(expected, causes);
    TEST_ASSERT_EQUAL_INT(result, plug_result(causes));
}

static void test_EXE_06_plug_in_sync(void)
{
    assert_causes(0, PLUG_IN_SYNC);
    TEST_ASSERT_EQUAL_INT(program.today, record.date);
    // L'ordre des tâches ne compte pas.
    schedule_task_t first = report.schedule.tasks[0];
    report.schedule.tasks[0] = report.schedule.tasks[3];
    report.schedule.tasks[3] = first;
    assert_causes(0, PLUG_IN_SYNC);
}

static void check_foreign_tasks(void)
{
    assert_causes(PLUG_SCHEDULE_MISTAKEN, PLUG_UNEXPLAINED);
    report.revision++;
    assert_causes(PLUG_SCHEDULE_CHANGED, PLUG_UNEXPLAINED);
    setUp();
}

static void test_EXE_06_1_other_tasks(void)
{
    report.schedule.count = 3; // Une extinction manque.
    check_foreign_tasks();
    report.schedule.tasks[1].minute++;
    check_foreign_tasks();
    report.schedule.tasks[1].on = true;
    check_foreign_tasks();
    report.schedule.tasks[0].duration = 0;
    check_foreign_tasks();
    report.schedule.tasks[0].days ^= 1u << 20;
    check_foreign_tasks();
    report.schedule.tasks[1] = report.schedule.tasks[0]; // Un doublon à la place d'une extinction.
    check_foreign_tasks();
    report.foreign_tasks = true;
    check_foreign_tasks();
}

static void test_EXE_06_2_unexpected_state(void)
{
    report.on = true;
    assert_causes(PLUG_STATE_UNKNOWN, PLUG_UNEXPLAINED);
    go_to(13, 10, 0, 0);
    report.on = false;
    assert_causes(PLUG_STATE_UNKNOWN, PLUG_UNEXPLAINED);
    report.source = PLUG_SOURCE_TIMER;
    assert_causes(PLUG_STATE_UNKNOWN, PLUG_UNEXPLAINED);
}

static void test_EXE_06_2_gesture(void)
{
    report.on = true;
    report.source = PLUG_SOURCE_BUTTON;
    assert_causes(PLUG_GESTURE, PLUG_ACCEPTED);
    // Un ordre du contrôleur n'est un geste que si l'utilisateur l'a demandé.
    report.source = PLUG_SOURCE_BLUETOOTH;
    assert_causes(PLUG_STATE_UNKNOWN, PLUG_UNEXPLAINED);
    record.manual_order = true;
    assert_causes(PLUG_GESTURE, PLUG_ACCEPTED);
    // Un geste n'explique pas une mauvaise programmation.
    report.schedule.count = 0;
    assert_causes(PLUG_GESTURE | PLUG_SCHEDULE_MISTAKEN, PLUG_UNEXPLAINED);
    // Un geste qui met la prise dans l'état prévu n'a rien de particulier (AFF-15).
    setUp();
    report.source = PLUG_SOURCE_BUTTON;
    assert_causes(0, PLUG_IN_SYNC);
}

static void test_EXE_06_2_state_near_a_change(void)
{
    // La prise a droit à une minute d'écart (EXE-02) : on ne conclut pas trop tôt.
    for (int on = 0; on < 2; on++) {
        report.on = on;
        go_to(13, 8, 59, 0);
        assert_causes(0, PLUG_IN_SYNC);
        go_to(13, 9, 1, 0);
        assert_causes(0, PLUG_IN_SYNC);
        go_to(13, 8, 58, 59);
        assert_causes(on ? PLUG_STATE_UNKNOWN : 0, on ? PLUG_UNEXPLAINED : PLUG_IN_SYNC);
        go_to(13, 9, 1, 1);
        assert_causes(on ? 0 : PLUG_STATE_UNKNOWN, on ? PLUG_IN_SYNC : PLUG_UNEXPLAINED);
        // À minuit, une plage d'hier peut finir, ou une plage de demain commencer.
        go_to(13, 0, 0, 30);
        assert_causes(0, PLUG_IN_SYNC);
    }
}

static void test_EXE_06_3_clock_conflict(void)
{
    report.time = utc + 60;
    assert_causes(0, PLUG_IN_SYNC);
    report.time = utc - 60;
    assert_causes(0, PLUG_IN_SYNC);
    report.time = utc + 61;
    assert_causes(PLUG_CLOCK_CONFLICT, PLUG_TO_CORRECT);
    report.time = utc - 61;
    assert_causes(PLUG_CLOCK_CONFLICT, PLUG_TO_CORRECT);
    // Une sortie contraire s'explique alors par l'heure.
    report.on = true;
    assert_causes(PLUG_CLOCK_CONFLICT, PLUG_TO_CORRECT);
}

static void test_EXE_06_4_interrupted_sending(void)
{
    record.sending = true;
    report.schedule.count = 1;
    report.revision += 5;
    assert_causes(PLUG_SEND_INTERRUPTED, PLUG_TO_CORRECT);
    report.on = true;
    assert_causes(PLUG_SEND_INTERRUPTED, PLUG_TO_CORRECT);
}

static void test_EXE_06_5_next_day_or_late_plug(void)
{
    // La dernière plage finit à 19:00. L'envoi de jeudi attend le prochain réveil, 35 minutes au plus.
    go_to(13, 18, 58, 0);
    report.on = true;
    assert_causes(0, PLUG_IN_SYNC);
    report.on = false;
    go_to(13, 19, 2, 0);
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
    go_to(13, 19, 35, 0);
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
    go_to(13, 19, 35, 1);
    assert_causes(PLUG_LATE, PLUG_TO_CORRECT);
    // La batterie du contrôleur est restée vide trois jours.
    go_to(16, 12, 0, 0);
    assert_causes(PLUG_LATE, PLUG_TO_CORRECT);
    // Des tâches inconnues ne sont pas un retard.
    report.schedule.tasks[0].minute++;
    assert_causes(PLUG_SCHEDULE_MISTAKEN, PLUG_UNEXPLAINED);
}

static void test_EXE_06_5_empty_day(void)
{
    // Aucune plage n'est active jeudi. Il est envoyé mercredi soir, puis remplacé par vendredi à minuit.
    slot_set_active(&program, 0, 1, false);
    slot_set_active(&program, 1, 1, false);
    go_to(13, 19, 5, 0);
    plug_record_sent(&record, &program, 1, 45);
    report.schedule = record.schedule;
    assert_causes(0, PLUG_IN_SYNC);
    go_to(14, 0, 0, 0);
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
    go_to(14, 12, 0, 0);
    assert_causes(PLUG_LATE, PLUG_TO_CORRECT);
}

static void test_EXE_06_5_first_sending_and_user_change(void)
{
    slot_set_span(&program, 1, (span_t){AT(18, 0), AT(20, 0)});
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
    // Un changement qui touche l'heure actuelle explique la sortie (SAI-11).
    slot_set_span(&program, 0, (span_t){AT(9, 0), AT(14, 0)});
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
    // Une prise neuve.
    record = (plug_record_t){0};
    report.schedule.count = 0;
    assert_causes(PLUG_OUTDATED, PLUG_TO_CORRECT);
}

static void test_EXE_06_6_summer_time(void)
{
    // Le 28 mars 2027, la prise manque l'allumage de 9:00.
    utc = sim_paris_ms(2027, 3, 28, 10, 0, 0) / 1000;
    program.today = local_from_utc(utc).date;
    plug_record_sent(&record, &program, 0, 40);
    report.schedule = record.schedule;
    report.time = utc;
    assert_causes(PLUG_SUMMER_TIME, PLUG_TO_CORRECT);
    // Le lendemain, ce n'est plus une explication.
    utc += 86400;
    program.today++;
    plug_record_sent(&record, &program, 0, 40);
    report.schedule = record.schedule;
    report.time = utc;
    assert_causes(PLUG_STATE_UNKNOWN, PLUG_UNEXPLAINED);
}

static void test_EXE_06_7_power_cut(void)
{
    go_to(13, 10, 0, 0);
    report.source = PLUG_SOURCE_INIT;
    report.has_time = false;
    assert_causes(PLUG_POWER_CUT, PLUG_TO_CORRECT);
    // L'heure est remise, mais la liaison a coupé avant l'allumage.
    report.has_time = true;
    assert_causes(PLUG_POWER_CUT, PLUG_TO_CORRECT);
    // Pendant que le contrôleur était déchargé.
    go_to(16, 10, 0, 0);
    report.has_time = false;
    assert_causes(PLUG_POWER_CUT | PLUG_LATE, PLUG_TO_CORRECT);
}

static void test_EXE_06_7_power_cut_after_a_gesture(void)
{
    go_to(13, 9, 30, 0);
    report.source = PLUG_SOURCE_BUTTON;
    plug_record_gesture(&record, &program, utc, &report);
    // Le redémarrage efface l'origine. Un geste déjà vu n'est pas oublié.
    go_to(13, 10, 0, 0);
    report.source = PLUG_SOURCE_INIT;
    report.has_time = false;
    plug_record_gesture(&record, &program, utc, &report);
    assert_causes(PLUG_POWER_CUT | PLUG_GESTURE, PLUG_TO_CORRECT);
    // L'allumage suivant ne tient plus compte du geste.
    go_to(13, 18, 30, 0);
    assert_causes(PLUG_POWER_CUT, PLUG_TO_CORRECT);
    // Rallumée entre-temps, la prise n'était plus éteinte à la main.
    go_to(13, 10, 0, 0);
    report.on = true;
    report.source = PLUG_SOURCE_BUTTON;
    plug_record_gesture(&record, &program, utc, &report);
    TEST_ASSERT_EQUAL_INT64(0, record.off_until);
}

static void test_EXE_06_incidents(void)
{
    TEST_ASSERT_FALSE(plug_is_incident(0));
    TEST_ASSERT_FALSE(plug_is_incident(PLUG_OUTDATED | PLUG_GESTURE));
    for (unsigned cause = PLUG_SEND_INTERRUPTED; cause <= PLUG_STATE_UNKNOWN; cause <<= 1) {
        TEST_ASSERT_TRUE(plug_is_incident(cause));
        TEST_ASSERT_TRUE(plug_is_incident(cause | PLUG_GESTURE));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_EXE_06_plug_in_sync);
    RUN_TEST(test_EXE_06_1_other_tasks);
    RUN_TEST(test_EXE_06_2_unexpected_state);
    RUN_TEST(test_EXE_06_2_gesture);
    RUN_TEST(test_EXE_06_2_state_near_a_change);
    RUN_TEST(test_EXE_06_3_clock_conflict);
    RUN_TEST(test_EXE_06_4_interrupted_sending);
    RUN_TEST(test_EXE_06_5_next_day_or_late_plug);
    RUN_TEST(test_EXE_06_5_empty_day);
    RUN_TEST(test_EXE_06_5_first_sending_and_user_change);
    RUN_TEST(test_EXE_06_6_summer_time);
    RUN_TEST(test_EXE_06_7_power_cut);
    RUN_TEST(test_EXE_06_7_power_cut_after_a_gesture);
    RUN_TEST(test_EXE_06_incidents);
    return UNITY_END();
}
