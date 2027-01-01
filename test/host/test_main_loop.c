// SPDX-License-Identifier: MPL-2.0
// Des parcours à travers la vraie boucle principale : le doigt touche des points de l'écran, qui met du temps à se
// dessiner. Les places viennent de specs/screen_design.md, pas du code.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "action_queue.h"
#include "durations.h"
#include "fake_plug.h"
#include "inbox.h"
#include "journal_note.h"
#include "local_time.h"
#include "loop.h"
#include "scenario.h"
#include "unity.h"

#define ANSWER_MS 3000 // La prise répond en 3 secondes.
#define NEVER INT64_MAX

static uint8_t page_bits[PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)], shown_bits[sizeof(page_bits)];
static page_t shown = {SCREEN_WIDTH, SCREEN_HEIGHT, shown_bits};
static loop_t loop;
static action_queue_t queue;
static sim_clock_t sim;
static scenario_t scenario;
static int64_t start_utc;

static struct {
    int draw_ms;
    int64_t drawn_at, answer_at; // NEVER si rien n'est en cours.
    fake_plug_t plug;
    exchange_request_t request;
    bool needs_agreement;
    exchange_report_t report;
    bool has_report;
    int draws, minute_draws, exchanges, sleeps, saves, failed_saves;
    bool flash_is_broken;
    journal_note_t notes[8]; // La file,
    int note_count;
    journal_note_t written[8]; // et le journal.
    int written_count;
} board;

static int64_t now_ms(void)
{
    return sim.us / 1000;
}

// Les tâches simulées ---------------------------------------------------------------------------------

static void post(action_t action)
{
    TEST_ASSERT_TRUE_MESSAGE(action_queue_push(&queue, action), "La file est pleine");
}

size_t inbox_take(action_t *actions, size_t max)
{
    return action_queue_pop(&queue, actions, max);
}

bool inbox_is_ready(void)
{
    return action_queue_is_ready(&queue);
}

void inbox_drawing_started(void)
{
    action_queue_drawing_started(&queue);
}

bool inbox_read_report(exchange_report_t *report)
{
    *report = board.report;
    return board.has_report;
}

bool inbox_take_note(journal_note_t *note)
{
    if (!board.note_count) {
        return false;
    }
    *note = board.notes[0];
    memmove(board.notes, board.notes + 1, --board.note_count * sizeof(board.notes[0]));
    return true;
}

static void write_journal(const journal_event_t *event)
{
    TEST_ASSERT_EQUAL_INT64_MESSAGE(NEVER, board.drawn_at, "Écrit pendant un dessin");
    TEST_ASSERT_LESS_THAN_INT(8, board.written_count);
    journal_note_copy(&board.written[board.written_count++], event);
}

static instant_t now(void)
{
    return (instant_t){.utc = start_utc + now_ms() / 1000, .ms = now_ms()};
}

static bool save(const app_saved_t *saved)
{
    (void)saved;
    board.saves++;
    board.failed_saves += board.flash_is_broken;
    return !board.flash_is_broken;
}

static void show(const page_t *page, bool only_minute)
{
    TEST_ASSERT_EQUAL_INT64_MESSAGE(NEVER, board.drawn_at, "Deux dessins à la fois");
    memcpy(shown_bits, page->bits, sizeof(shown_bits));
    board.drawn_at = now_ms() + board.draw_ms;
    board.draws++;
    board.minute_draws += only_minute;
}

static void start_exchange(const exchange_request_t *request)
{
    TEST_ASSERT_EQUAL_INT64_MESSAGE(NEVER, board.answer_at, "Deux échanges à la fois");
    board.request = *request;
    board.exchanges++;
    board.needs_agreement = fake_plug_needs_correction(&board.plug, request, now().utc);
    board.answer_at = now_ms() + ANSWER_MS;
}

static void correct(uint32_t number)
{
    TEST_ASSERT_EQUAL_UINT32(board.request.number, number);
    board.needs_agreement = false;
    board.answer_at = now_ms() + ANSWER_MS;
}

static void abandon_exchange(uint32_t number)
{
    (void)number;
    TEST_FAIL_MESSAGE("La prise répond toujours : rien à abandonner");
}

static void sleep_now(int seconds)
{
    TEST_ASSERT_GREATER_THAN_INT(0, seconds);
    TEST_ASSERT_EQUAL_INT64_MESSAGE(NEVER, board.drawn_at, "Endormi pendant un dessin");
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, board.note_count, "Endormi sans écrire au journal");
    board.sleeps++;
}

static const main_loop_functions_t functions = {now, save, show, start_exchange, correct, abandon_exchange, write_journal,
                                                sleep_now};

static void run_tasks(void)
{
    if (now_ms() >= board.drawn_at) {
        board.drawn_at = NEVER;
        post((action_t){.role = ACTION_DRAWN, .type = ACTION_SCREEN_DRAWN});
    }
    if (now_ms() >= board.answer_at) {
        board.answer_at = NEVER;
        uint32_t number = board.request.number;
        if (board.needs_agreement) {
            post((action_t){.type = ACTION_CORRECTION_STARTED, .exchange.number = number});
        } else {
            board.report = fake_plug_answer(&board.plug, &board.request, now().utc);
            board.has_report = true;
            post((action_t){.type = ACTION_EXCHANGE_DONE, .exchange.number = number});
        }
    }
}

// Fait tourner la boucle jusqu'à cette heure.
static void advance(int64_t until_us, void *context)
{
    (void)context;
    for (int turns = 0;; turns++) {
        TEST_ASSERT_LESS_THAN_INT_MESSAGE(100000, turns, "La boucle tourne sans cesse");
        run_tasks();
        loop_turn(&loop);
        if (inbox_is_ready()) {
            continue;
        }
        int64_t next = now_ms() + loop_wait_ms(&loop);
        next = board.drawn_at < next ? board.drawn_at : next;
        next = board.answer_at < next ? board.answer_at : next;
        if (next * 1000 > until_us) {
            break;
        }
        sim.us = next * 1000;
    }
    sim.us = until_us;
}

static void deliver(const scenario_event_t *event, void *context)
{
    (void)context;
    static bool down;
    if (event->kind == SCENARIO_TOUCH) {
        if (!down) { // Comme le pilote : le début de l'appui, puis le lever.
            post((action_t){.type = ACTION_TOUCH, .x = event->x, .y = event->y});
        }
        down = true;
    } else if (event->kind == SCENARIO_LIFT) {
        down = false;
        post((action_t){.role = ACTION_RELEASED, .type = ACTION_LIFT});
    } else if (event->kind == SCENARIO_WHEEL) {
        post((action_t){.type = ACTION_WHEEL_DOWN});
    }
}

static void play(void)
{
    scenario_play(&scenario, advance, deliver, NULL);
    advance(sim.us, NULL);
    scenario_init(&scenario, &sim);
}

static void wait(int64_t ms)
{
    advance(sim.us + ms * 1000, NULL);
}

// Où toucher ------------------------------------------------------------------------------------------

// Le nom de la plage à cette place, dans l'ordre du temps.
static void tap_slot(int place, int count)
{
    int above = (count + 1) / 2, rank = place < above ? place : place - above;
    int in_row = place < above ? above : count - above;
    float angle = (rank - (in_row - 1) / 2.0f) * (count > 4 ? 29 : 38) * (float)M_PI / 180;
    float radius = (count > 4 ? 307 : 293) - (place < above ? 0 : 2);
    scenario_tap(&scenario, lroundf(270 + radius * sinf(angle)),
                 lroundf(440 + (place < above ? -1 : 1) * radius * cosf(angle)));
}

static void tap_day(int day)
{
    scenario_tap(&scenario, 54 + 72 * day, 864);
}

static bool is_chosen(int slot, int day)
{
    return slot_is_active(&loop.state.program, slot, day);
}

// La scène --------------------------------------------------------------------------------------------

static main_loop_start_t start;

// Quatre plages, créées dans l'ordre du temps. Le mercredi 13 janvier 2027 à 12:00.
void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    memset(&board, 0, sizeof(board));
    board.draw_ms = 600;
    board.drawn_at = board.answer_at = NEVER;
    sim_clock_init(&sim, 0);
    sim.us = 1000000;
    start_utc = utc_from_local(20831, 12 * 3600) - 1;
    action_queue_init(&queue);
    scenario_init(&scenario, &sim);
    start = (main_loop_start_t){.clock_known = true, .charge = 80, .cause = ACTION_WOKEN_BY_WHEEL};
    app_saved_t *saved = &start.saved;
    program_set_today(&saved->program, 20831);
    slot_add(&saved->program, "Tigre", (span_t){7 * 60, 8 * 60});
    slot_add(&saved->program, "Glacier", (span_t){9 * 60, 10 * 60});
    slot_add(&saved->program, "Objectif", (span_t){18 * 60, 19 * 60});
    slot_add(&saved->program, "Long", (span_t){20 * 60, 22 * 60});
    slot_set_active(&saved->program, 2, 0, true); // Il reste une plage : l'écran montre aujourd'hui.
    saved->accepted = saved->program;
    saved->provisioned = saved->reached = true;
    saved->contact_utc = start_utc;
    saved->verified_at = saved->tried_at = start_utc;
    board.plug.schedule = schedule_for_day(&saved->program, 0);
    plug_record_sent(&saved->record, &saved->program, 0, 0);
    loop_init(&loop, &functions, page_bits);
    loop_start(&loop, &start);
}

void tearDown(void)
{
}

// Parcours ---------------------------------------------------------------------------------------------

static void test_SAI_01_one_tap_chooses_or_removes_each_slot(void)
{
    wait(20000); // L'échange du réveil et sa confirmation.
    for (int slot = 0; slot < 4; slot++) {
        bool before = is_chosen(slot, 0);
        tap_slot(slot, 4);
        play();
        TEST_ASSERT_EQUAL(!before, is_chosen(slot, 0));
        tap_slot(slot, 4);
        play();
        TEST_ASSERT_EQUAL(before, is_chosen(slot, 0));
    }
}

// Le réglage d'une heure, l'autre moitié de ces deux besoins, est dans le ticket #35.
static void test_SAI_09_today_is_chosen_like_any_other_day(void)
{
    for (int day = 0; day < DAY_COUNT; day++) {
        setUp();
        wait(20000);
        tap_day(day);
        scenario_wait(&scenario, 1000);
        for (int slot = 0; slot < 4; slot++) {
            tap_slot(slot, 4);
            scenario_wait(&scenario, 200);
        }
        play();
        for (int other = 0; other < DAY_COUNT; other++) {
            for (int slot = 0; slot < 4; slot++) {
                bool before = other == 0 && slot == 2;
                TEST_ASSERT_EQUAL(other == day ? !before : before, is_chosen(slot, other));
            }
        }
    }
}

static void test_AFF_01_choose_and_check_without_leaving_the_screen(void)
{
    wait(20000);
    tap_day(3);
    tap_slot(1, 4);
    play();
    wait(2000);
    // Le trait sous le nom, la forme pleine dans l'anneau et celle du semainier : tout est sur le même écran.
    float name = 19 * (float)M_PI / 180, ring = 9.5f * (float)M_PI / 6;
    TEST_ASSERT_TRUE(paint_is_black(&shown, lroundf(270 + 266 * sinf(name)), lroundf(440 - 266 * cosf(name))));
    TEST_ASSERT_TRUE(paint_is_black(&shown, lroundf(270 + 172 * sinf(ring)), lroundf(440 - 172 * cosf(ring))));
    TEST_ASSERT_TRUE(paint_is_black(&shown, lroundf(54 + 3 * 72 + 13 * sinf(ring)), lroundf(864 - 13 * cosf(ring))));
}

// Un même appui a le même effet, que le changement précédent soit en attente, en cours d'envoi ou confirmé.
static void test_SAI_05_a_tap_has_the_same_effect_during_an_exchange(void)
{
    exchange_phase_t phases[] = {EXCHANGE_NONE, EXCHANGE_WAITING, EXCHANGE_RUNNING, EXCHANGE_CONFIRMED};
    int waits[] = {60000, 2000, SEND_DELAY_MS + 1000, SEND_DELAY_MS + 2 * ANSWER_MS + 2000};
    for (int i = 0; i < 4; i++) {
        setUp();
        wait(20000);
        tap_slot(3, 4);
        play();
        wait(waits[i]);
        TEST_ASSERT_EQUAL_INT(phases[i], loop.state.exchange.phase);
        tap_slot(0, 4);
        play();
        TEST_ASSERT_TRUE(is_chosen(0, 0));
        TEST_ASSERT_TRUE(is_chosen(3, 0));
    }
}

static void test_quick_taps_are_all_kept_when_the_screen_is_very_slow(void)
{
    wait(1000);
    board.draw_ms = 3000;
    tap_day(1);
    tap_slot(0, 4);
    tap_slot(3, 4);
    tap_day(2);
    tap_slot(1, 4);
    play();
    wait(10000);
    TEST_ASSERT_TRUE(is_chosen(0, 1) && is_chosen(3, 1) && is_chosen(1, 2));
    TEST_ASSERT_FALSE(is_chosen(0, 0) || is_chosen(3, 0) || is_chosen(1, 0) || is_chosen(1, 1));
    TEST_ASSERT_EQUAL_INT(2, loop.drawn.shown_day);
}

// Une cinquième plage déplace les noms. Un appui se lit sur l'écran que l'utilisateur voit, jusqu'à la fin du dessin.
static void test_a_tap_is_read_on_the_screen_the_user_sees(void)
{
    board.draw_ms = 3000;
    wait(20000);
    slot_add(&loop.state.program, "Balai", (span_t){23 * 60, 24 * 60});
    wait(1000); // Le nouvel écran se dessine.
    TEST_ASSERT_NOT_EQUAL_INT64(NEVER, board.drawn_at);
    tap_slot(2, 4); // En bas à gauche : Objectif sur l'ancien écran, Long sur le nouveau.
    play();
    TEST_ASSERT_FALSE(is_chosen(2, 0));
    TEST_ASSERT_FALSE(is_chosen(3, 0));
    wait(10000);
    tap_slot(3, 5);
    play();
    TEST_ASSERT_TRUE(is_chosen(3, 0));
}

static void test_a_touch_before_the_first_screen_does_nothing(void)
{
    tap_slot(0, 4);
    play();
    wait(5000);
    TEST_ASSERT_FALSE(is_chosen(0, 0));
}

// Le temps ----------------------------------------------------------------------------------------------

static void test_the_hour_advances_every_minute_alone(void)
{
    wait(30000); // L'échange du réveil et sa confirmation.
    scenario_tap(&scenario, 270, 440); // Sans effet, mais l'écran ne se verrouille pas pendant ce test.
    play();
    wait(31000);
    int draws = board.draws, minutes = board.minute_draws;
    TEST_ASSERT_EQUAL_INT(12 * 60 + 1, loop.drawn.minute);
    wait(50000);
    TEST_ASSERT_EQUAL_INT(draws, board.draws);
    wait(10000);
    TEST_ASSERT_EQUAL_INT(draws + 1, board.draws);
    TEST_ASSERT_EQUAL_INT(minutes + 1, board.minute_draws);
    TEST_ASSERT_EQUAL_INT(12 * 60 + 2, loop.drawn.minute);
}

static void test_the_locked_screen_is_drawn_once_then_sleeps(void)
{
    wait(LOCK_DELAY_MS + 5000);
    TEST_ASSERT_EQUAL_INT(CENTER_LOGO, loop.drawn.center);
    TEST_ASSERT_GREATER_THAN_INT(0, board.sleeps);
    int draws = board.draws;
    wait(10 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(draws, board.draws);
    tap_slot(0, 4);
    play();
    TEST_ASSERT_FALSE(is_chosen(0, 0)); // Le toucher est ignoré.
    scenario_wheel(&scenario, SCENARIO_WHEEL_DOWN);
    play();
    wait(1000);
    TEST_ASSERT_TRUE(loop.state.screen.unlocked);
    TEST_ASSERT_EQUAL_INT(draws + 1, board.draws);
}

static void test_a_failed_save_is_tried_again_once_at_a_time(void)
{
    wait(20000);
    board.flash_is_broken = true;
    board.saves = 0;
    tap_slot(0, 4);
    play();
    TEST_ASSERT_GREATER_THAN_INT(0, board.failed_saves);
    TEST_ASSERT_LESS_OR_EQUAL_INT(2, board.saves);
    TEST_ASSERT_TRUE(is_chosen(0, 0));
}

static void test_the_choices_reach_the_plug(void)
{
    wait(20000);
    tap_slot(0, 4);
    tap_slot(3, 4);
    play();
    wait(SEND_DELAY_MS + 2 * ANSWER_MS + 1000);
    schedule_t wanted = schedule_for_day(&loop.state.program, 0);
    TEST_ASSERT_TRUE(schedule_equal(&wanted, &board.plug.schedule));
    TEST_ASSERT_EQUAL_INT(CONFIRMED_SAVED, loop.state.exchange.confirmation);
}

// Le journal --------------------------------------------------------------------------------------------

static void post_sync(void)
{
    // Ces données disparaissent au retour : la boucle doit en avoir sa propre copie.
    program_t program = start.saved.program;
    plug_record_t record = {.confirmed = true, .revision = 41};
    plug_report_t report = {.revision = 42, .on = true};
    journal_event_t event = {.kind = JOURNAL_SYNC, .utc = now().utc, .sync = {&program, &record, &report, PLUG_GESTURE}};
    journal_note_copy(&board.notes[board.note_count++], &event);
    memset(&program, 0xff, sizeof(program));
    memset(&record, 0xff, sizeof(record));
    memset(&report, 0xff, sizeof(report));
}

static void test_JRN_01_an_event_is_written_once_the_screen_is_drawn(void)
{
    wait(20000);
    tap_slot(0, 4);
    play();
    TEST_ASSERT_NOT_EQUAL_INT64(NEVER, board.drawn_at);
    post_sync();
    wait(100);
    TEST_ASSERT_EQUAL_INT(0, board.written_count);
    wait(1000);
    TEST_ASSERT_EQUAL_INT(1, board.written_count);
    const journal_event_t *event = journal_note_event(&board.written[0]);
    TEST_ASSERT_EQUAL_INT(JOURNAL_SYNC, event->kind);
    TEST_ASSERT_EQUAL_INT(80, event->battery);
    TEST_ASSERT_EQUAL_INT(JOURNAL_TEMPERATURE_UNKNOWN, event->temperature);
    TEST_ASSERT_TRUE(program_equal(&start.saved.program, event->sync.program));
    TEST_ASSERT_EQUAL_INT(41, event->sync.record->revision);
    TEST_ASSERT_EQUAL_INT(42, event->sync.report->revision);
}

static void test_JRN_01_1_a_periodic_wake_up_is_noted(void)
{
    wait(20000);
    TEST_ASSERT_EQUAL_INT(0, board.written_count); // Réveillé à la molette.
    start.cause = ACTION_WOKEN_BY_CLOCK;
    loop_init(&loop, &functions, page_bits);
    loop_start(&loop, &start);
    wait(20000);
    TEST_ASSERT_EQUAL_INT(1, board.written_count);
    TEST_ASSERT_EQUAL_INT(JOURNAL_WAKE_UP, board.written[0].event.kind);
    TEST_ASSERT_GREATER_THAN_INT(0, board.sleeps);
}

static void test_JRN_01_2_a_failed_save_is_noted(void)
{
    wait(20000);
    board.flash_is_broken = true;
    tap_slot(0, 4);
    play();
    wait(1000);
    TEST_ASSERT_EQUAL_INT(1, board.written_count);
    TEST_ASSERT_EQUAL_INT(JOURNAL_ERROR, board.written[0].event.kind);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_SAI_01_one_tap_chooses_or_removes_each_slot);
    RUN_TEST(test_SAI_09_today_is_chosen_like_any_other_day);
    RUN_TEST(test_AFF_01_choose_and_check_without_leaving_the_screen);
    RUN_TEST(test_SAI_05_a_tap_has_the_same_effect_during_an_exchange);
    RUN_TEST(test_quick_taps_are_all_kept_when_the_screen_is_very_slow);
    RUN_TEST(test_a_tap_is_read_on_the_screen_the_user_sees);
    RUN_TEST(test_a_touch_before_the_first_screen_does_nothing);
    RUN_TEST(test_the_hour_advances_every_minute_alone);
    RUN_TEST(test_the_locked_screen_is_drawn_once_then_sleeps);
    RUN_TEST(test_a_failed_save_is_tried_again_once_at_a_time);
    RUN_TEST(test_the_choices_reach_the_plug);
    RUN_TEST(test_JRN_01_an_event_is_written_once_the_screen_is_drawn);
    RUN_TEST(test_JRN_01_1_a_periodic_wake_up_is_noted);
    RUN_TEST(test_JRN_01_2_a_failed_save_is_noted);
    return UNITY_END();
}
