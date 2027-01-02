// SPDX-License-Identifier: MPL-2.0
// Journée à envoyer à la prise, et ce que la prise en fait.
#include <stdio.h>
#include <string.h>

#include "local_time.h"
#include "program.h"
#include "random_runs.h"
#include "schedule.h"
#include "sim_clock.h"
#include "sim_plug.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define SPAN(h1, m1, h2, m2) ((span_t){AT(h1, m1), AT(h2, m2)})
#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define BUT(day) (0xfffffffeu & ~(1u << (day)))

static program_t program;
static sim_clock_t sim_time;
static sim_plug_t plug;

// Aujourd'hui est le mercredi 13 janvier 2027.
static int64_t wednesday_ms(void)
{
    return sim_paris_ms(2027, 1, 13, 0, 0, 0);
}

static void call(const char *method, const char *params)
{
    static char response[8192];
    char request[640];
    snprintf(request, sizeof(request), "{\"id\":1,\"src\":\"test\",\"method\":\"%s\",\"params\":%s}", method,
             params);
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED, sim_plug_call(&plug, request, response, sizeof(response)));
    TEST_ASSERT_NULL_MESSAGE(strstr(response, "\"error\""), response);
}

void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    program = (program_t){.today = local_from_utc(wednesday_ms() / 1000).date};
    sim_clock_init(&sim_time, wednesday_ms());
    sim_plug_init(&plug, &sim_time);
    sim_plug_set_drift(&plug, 0);
    TEST_ASSERT_TRUE(sim_plug_connect(&plug));
    call("Sys.SetConfig", "{\"config\":{\"location\":{\"tz\":\"Europe/Paris\"}}}");
    char params[64];
    snprintf(params, sizeof(params), "{\"unixtime\":%lld}", (long long)(wednesday_ms() / 1000));
    call("Sys.SetTime", params);
}

void tearDown(void)
{
}

static const char *const NAMES[SLOT_MAX] = {"Tigre", "Glacier", "Lucarne", "Musique", "Balai"};

// Ajoute une plage, active ce jour seulement.
static void add(int day, span_t span)
{
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_add(&program, NAMES[program.count], span));
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_set_active(&program, program.count - 1, day, true));
}

static void go_to(int day, int minute, int second)
{
    sim_clock_go_to(&sim_time, wednesday_ms() + ((day * DAY_END + minute) * 60LL + second) * 1000);
}

static void send(schedule_t tasks)
{
    call("Schedule.DeleteAll", "{}");
    for (int i = 0; i < tasks.count; i++) {
        schedule_task_t task = tasks.tasks[i];
        char days[96] = "", params[400], duration[32] = "";
        for (int day = 1; day <= 31; day++) {
            if (task.days >> day & 1) {
                sprintf(days + strlen(days), "%s%d", days[0] ? "," : "", day);
            }
        }
        if (task.duration) {
            sprintf(duration, ",\"toggle_after\":%d", task.duration * 60);
        }
        snprintf(params, sizeof(params),
                 "{\"enable\":true,\"timespec\":\"0 %d %d %s * * 2026-2199\",\"calls\":[{\"method\":"
                 "\"Switch.Set\",\"params\":{\"id\":0,\"on\":%s%s}}]}",
                 task.minute % 60, task.minute / 60, days, task.on ? "true" : "false", duration);
        call("Schedule.Create", params);
    }
}

static void set_output(int minutes)
{
    char params[80];
    snprintf(params, sizeof(params), "{\"id\":0,\"on\":%s,\"toggle_after\":%d}", minutes ? "true" : "false",
             minutes * 60);
    call("Switch.Set", params);
}

// Changements de la sortie, en minutes depuis mercredi 0:00.
static void assert_changes(const int *minutes, int count)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(count, sim_plug_change_count(&plug), "nombre de changements");
    for (int i = 0; i < count; i++) {
        sim_plug_change_t change = sim_plug_change(&plug, i);
        TEST_ASSERT_EQUAL_INT(minutes[i], (change.at_ms - wednesday_ms()) / SIM_MINUTE_MS);
        TEST_ASSERT_EQUAL_INT(i % 2 == 0, change.on);
    }
}
#define ASSERT_CHANGES(...) \
    assert_changes((const int[]){__VA_ARGS__}, COUNT(((const int[]){__VA_ARGS__})))

static void assert_tasks(int day, const schedule_task_t *expected, int count)
{
    schedule_t wanted = {.count = count}, tasks = schedule_for_day(&program, day);
    memcpy(wanted.tasks, expected, count * sizeof(*expected));
    TEST_ASSERT_EQUAL_INT(count, tasks.count);
    TEST_ASSERT_TRUE_MESSAGE(schedule_equal(&wanted, &tasks), "les tâches diffèrent");
}
#define ASSERT_TASKS(day, ...) \
    assert_tasks(day, (const schedule_task_t[]){__VA_ARGS__}, COUNT(((const schedule_task_t[]){__VA_ARGS__})))

// Exemples de design.md, « Envoi du lendemain dès le soir » ------------------------------------

static void test_PLG_02_tasks_of_the_union(void)
{
    add(0, SPAN(9, 0, 10, 0));
    add(0, SPAN(9, 30, 11, 0));
    add(0, SPAN(18, 0, 19, 0));
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, AT(8, 0)));
    ASSERT_TASKS(0, {AT(9, 0), true, 120, BUT(12)}, {AT(11, 0), false, 0, BUT(12)},
                 {AT(18, 0), true, 60, BUT(12)}, {AT(19, 0), false, 0, BUT(12)});
    send(schedule_for_day(&program, 0));
    go_to(0, DAY_END - 1, 0);
    ASSERT_CHANGES(AT(9, 0), AT(11, 0), AT(18, 0), AT(19, 0));
}

static void test_EXE_03_3_tomorrow_does_not_run_today(void)
{
    add(0, SPAN(8, 0, 9, 0));
    add(1, SPAN(14, 0, 15, 0));
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, AT(8, 59)));
    TEST_ASSERT_EQUAL_INT(1, day_to_send(&program, AT(9, 0)));
    ASSERT_TASKS(1, {AT(14, 0), true, 60, BUT(13)}, {AT(15, 0), false, 0, BUT(13)});
    // Contrôleur éteint après l'envoi : rien mercredi, puis la même journée trois jours de suite.
    go_to(0, AT(9, 30), 0);
    send(schedule_for_day(&program, 1));
    go_to(4, 0, 0);
    ASSERT_CHANGES(1 * DAY_END + AT(14, 0), 1 * DAY_END + AT(15, 0), 2 * DAY_END + AT(14, 0),
                   2 * DAY_END + AT(15, 0), 3 * DAY_END + AT(14, 0), 3 * DAY_END + AT(15, 0));
}

static void test_EXE_03_change_after_sending(void)
{
    add(0, SPAN(8, 0, 9, 0));
    add(1, SPAN(14, 0, 15, 0));
    add(0, SPAN(12, 0, 13, 0)); // Ajoutée à 10:00, alors que la prise contient jeudi.
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, AT(10, 0)));
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, AT(12, 59)));
    TEST_ASSERT_EQUAL_INT(1, day_to_send(&program, AT(13, 0)));
}

static void test_EXE_03_day_without_slot(void)
{
    TEST_ASSERT_EQUAL_INT(1, day_to_send(&program, 0));
    TEST_ASSERT_EQUAL_INT(0, schedule_for_day(&program, 1).count);
    add(1, SPAN(14, 0, 15, 0));
    TEST_ASSERT_EQUAL_INT(1, day_to_send(&program, 0));
}

static void test_EXE_03_day_that_ends_late(void)
{
    add(0, SPAN(22, 0, 23, 25));
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, AT(23, 24)));
    TEST_ASSERT_EQUAL_INT(1, day_to_send(&program, AT(23, 25)));
    slot_set_span(&program, 0, SPAN(22, 0, 24, 0));
    TEST_ASSERT_EQUAL_INT(0, day_to_send(&program, DAY_END - 1));
}

static void test_PLG_03_end_at_midnight(void)
{
    add(0, SPAN(22, 0, 24, 0));
    add(1, SPAN(8, 0, 9, 0));
    ASSERT_TASKS(0, {AT(22, 0), true, 120, BUT(12)}, {0, false, 0, BUT(13)});
}

static void test_PLG_03_no_cut_at_midnight(void)
{
    add(0, SPAN(22, 0, 24, 0));
    add(1, SPAN(0, 0, 1, 0));
    ASSERT_TASKS(0, {AT(22, 0), true, 180, BUT(12)}, {AT(1, 0), false, 0, BUT(13)});
    ASSERT_TASKS(1, {0, true, 60, BUT(13)}, {AT(1, 0), false, 0, BUT(13)});
    // Avec ou sans l'envoi de jeudi à minuit.
    for (int alive = 0; alive < 2; alive++) {
        sim_clock_init(&sim_time, wednesday_ms());
        sim_plug_clear_changes(&plug);
        go_to(0, AT(12, 0), 0);
        send(schedule_for_day(&program, 0));
        if (alive) {
            go_to(1, 0, 5);
            send(schedule_for_day(&program, 1));
        }
        go_to(1, AT(12, 0), 0);
        ASSERT_CHANGES(AT(22, 0), DAY_END + AT(1, 0));
        setUp();
        add(0, SPAN(22, 0, 24, 0));
        add(1, SPAN(0, 0, 1, 0));
    }
}

static void test_PLG_03_next_day_is_full(void)
{
    // Allumée de mercredi 22:00 à jeudi 24:00. Aucune plage n'est active vendredi.
    add(0, SPAN(22, 0, 24, 0));
    add(1, SPAN(0, 0, 24, 0));
    ASSERT_TASKS(0, {AT(22, 0), true, 26 * 60, BUT(12)}, {0, false, 0, BUT(13) & BUT(14)});
    go_to(0, AT(12, 0), 0);
    send(schedule_for_day(&program, 0));
    go_to(2, AT(12, 0), 0);
    ASSERT_CHANGES(AT(22, 0), 2 * DAY_END);
}

static void test_PLG_03_time_left_goes_past_midnight(void)
{
    add(0, SPAN(22, 0, 24, 0));
    add(1, SPAN(0, 0, 1, 0));
    TEST_ASSERT_EQUAL_INT(0, minutes_left_on(&program, AT(21, 59)));
    TEST_ASSERT_EQUAL_INT(180, minutes_left_on(&program, AT(22, 0)));
    TEST_ASSERT_EQUAL_INT(90, minutes_left_on(&program, AT(23, 30)));
}

static void test_PLG_03_end_that_would_cut_the_same_day(void)
{
    add(0, SPAN(0, 0, 1, 0));
    add(0, SPAN(22, 0, 24, 0));
    ASSERT_TASKS(0, {0, true, 60, BUT(12)}, {AT(1, 0), false, 0, BUT(12)},
                 {AT(22, 0), true, 120, BUT(12)});
}

// Des semaines au hasard ------------------------------------------------------------------------

static span_t random_span(random_t *random)
{
    int start = random_between(random, 0, 3) ? random_between(random, 0, 285) * 5 : 0;
    int end = random_between(random, 0, 2) ? start + random_between(random, 3, 100) * 5 : DAY_END;
    return (span_t){start, end > DAY_END ? DAY_END : end};
}

// Le contrôleur se réveille chaque minute, ou toutes les 30 minutes et à minuit.
// Chaque minute, la prise suit déjà les plages avant que le contrôleur ne fasse quoi que ce soit.
static void follow_a_week(random_t *random)
{
    setUp();
    for (int slot = 0; slot < SLOT_MAX; slot++) {
        slot_add(&program, NAMES[slot], random_span(random));
    }
    for (int day = 0; day < DAY_COUNT; day++) {
        program.active[day] = random_between(random, 0, 31) & random_between(random, 0, 31);
    }
    schedule_t sent = {0};
    int last_end = 0, period = random_chance(random, 50) ? 1 : 30;
    int offset = random_between(random, 0, period - 1), sent_day = 0;
    for (int day = 0; day < DAY_COUNT - 1; day++) {
        program_set_today(&program, program.today + (day > 0));
        day_union_t today = day_union(&program, 0);
        for (int minute = 0; minute < DAY_END; minute++) {
            go_to(day, minute, 1);
            bool wanted = union_is_on(&today, minute * 60);
            // Limite acceptée : sans réveil entre la fin de la journée et minuit, la suivante part à minuit.
            // Deux plages qui se touchent à minuit n'en font pas partie.
            bool touching = last_end == DAY_END && wanted;
            bool late = minute == 0 && (day == 0 || (sent_day == 0 && !touching));
            if (sim_plug_is_on(&plug) != wanted) {
                char where[64];
                snprintf(where, sizeof(where), "jour %d, %d:%02d", day, minute / 60, minute % 60);
                TEST_ASSERT_TRUE_MESSAGE(late, where);
                set_output(minutes_left_on(&program, minute));
            }
            if (minute && minute % period != offset) {
                continue;
            }
            sent_day = day_to_send(&program, minute);
            schedule_t tasks = schedule_for_day(&program, sent_day);
            if (!schedule_equal(&tasks, &sent)) {
                send(tasks);
                sent = tasks;
                // À minuit, une tâche de la veille a pu raccourcir l'allumage en cours.
                if (wanted) {
                    set_output(minutes_left_on(&program, minute));
                }
            }
        }
        last_end = today.count ? today.spans[today.count - 1].end : 0;
    }
}

static void test_PLG_03_random_weeks(void)
{
    random_runs(20, follow_a_week);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_02_tasks_of_the_union);
    RUN_TEST(test_EXE_03_3_tomorrow_does_not_run_today);
    RUN_TEST(test_EXE_03_change_after_sending);
    RUN_TEST(test_EXE_03_day_without_slot);
    RUN_TEST(test_EXE_03_day_that_ends_late);
    RUN_TEST(test_PLG_03_end_at_midnight);
    RUN_TEST(test_PLG_03_no_cut_at_midnight);
    RUN_TEST(test_PLG_03_next_day_is_full);
    RUN_TEST(test_PLG_03_time_left_goes_past_midnight);
    RUN_TEST(test_PLG_03_end_that_would_cut_the_same_day);
    RUN_TEST(test_PLG_03_random_weeks);
    return UNITY_END();
}
