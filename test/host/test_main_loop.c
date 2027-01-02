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
#include "random_runs.h"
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
    int draws, minute_draws, dial_draws, exchanges, sleeps, saves, failed_saves;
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

// La console.
static struct {
    technical_mode_t mode;
    program_t program;
    bool has_request;
    slot_request_t request;
    int answers;
    slot_result_t result;
} console;

void inbox_set_entry(technical_mode_t mode, const app_state_t *state)
{
    console.mode = mode;
    console.program = state->program;
}

bool inbox_read_slot_request(slot_request_t *request)
{
    bool found = console.has_request;
    *request = console.request;
    console.has_request = false;
    return found;
}

void inbox_answer_slot_request(slot_result_t result)
{
    console.answers++;
    console.result = result;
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

static void show(const page_t *page, show_t what)
{
    TEST_ASSERT_EQUAL_INT64_MESSAGE(NEVER, board.drawn_at, "Deux dessins à la fois");
    memcpy(shown_bits, page->bits, sizeof(shown_bits));
    board.drawn_at = now_ms() + board.draw_ms;
    board.draws++;
    board.minute_draws += what == SHOW_MINUTE;
    board.dial_draws += what == SHOW_DIAL;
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
        post((action_t){.type = ACTION_SCREEN_DRAWN});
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
        // Comme le pilote : le début de l'appui, chaque mouvement, puis le lever.
        post((action_t){.type = down ? ACTION_MOVE : ACTION_TOUCH, .point = {event->x, event->y, now_ms()}});
        down = true;
    } else if (event->kind == SCENARIO_LIFT) {
        down = false;
        post((action_t){.type = ACTION_LIFT});
    } else if (event->kind == SCENARIO_WHEEL) {
        post((action_t){.type = event->wheel == SCENARIO_WHEEL_UP ? ACTION_WHEEL_UP : ACTION_WHEEL_DOWN});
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
    TEST_ASSERT_TRUE_MESSAGE(scenario_is_over(&scenario), "Des gestes attendent encore play()");
    advance(sim.us + ms * 1000, NULL);
    scenario_init(&scenario, &sim); // Le geste suivant part de maintenant.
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

// L'heure de début ou de fin de la plage à cette place, parmi quatre.
typedef struct {
    int x, y;
} place_t;

static place_t hour_of_slot(int place, bool end)
{
    bool below = place >= 2;
    float radius = 266 + (below ? 57 : 67), angle = (place % 2 ? 19 : -19) * (float)M_PI / 180;
    angle += (end ? 1 : -1) * 40 / radius;
    return (place_t){lroundf(270 + radius * sinf(angle)), lroundf(440 + (below ? 1 : -1) * radius * cosf(angle))};
}

static void tap_at(place_t place)
{
    scenario_tap(&scenario, place.x, place.y);
}

// Le cadran ouvert par un doigt posé là. Son centre ne suit le doigt que dans ces limites.
static place_t dial_center(place_t finger)
{
    int x = finger.x < 236 ? 236 : finger.x > 304 ? 304 : finger.x, y = finger.y;
    return (place_t){x, y < 440 ? y < 236 ? 236 : y > 244 ? 244 : y : y < 700 ? 700 : y > 724 ? 724 : y};
}

static place_t around(place_t center, float turn, float radius)
{
    float angle = turn * 2 * (float)M_PI;
    return (place_t){lroundf(center.x + radius * sinf(angle)), lroundf(center.y - radius * cosf(angle))};
}

static place_t dial_hour(place_t center, int hour)
{
    return around(center, hour % 12 / 12.0f, hour < 12 ? 88 : 136);
}

static place_t dial_minutes(place_t center, int minute)
{
    return around(center, minute / 60.0f, 199);
}

static void open_dial(place_t hour)
{
    tap_at(hour);
    scenario_wait(&scenario, 1200); // Le temps de le voir, pas celui de sa fermeture.
}

static void tap_day(int day)
{
    scenario_tap(&scenario, 54 + 72 * day, 864);
}

static bool is_chosen(int slot, int day)
{
    return slot_is_active(&loop.state.program, slot, day);
}

static span_t span_of(int slot)
{
    return loop.state.program.slots[slot].span;
}

#define ASSERT_SPAN(slot, from, to) do { \
        TEST_ASSERT_EQUAL_INT(from, span_of(slot).start); \
        TEST_ASSERT_EQUAL_INT(to, span_of(slot).end); \
    } while (0)

// La scène --------------------------------------------------------------------------------------------

static main_loop_start_t start;

// Quatre plages, créées dans l'ordre du temps. Le mercredi 13 janvier 2027 à 12:00.
void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    memset(&board, 0, sizeof(board));
    memset(&console, 0, sizeof(console));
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

// Une heure change pour tous les jours à la fois. Le même geste la règle, quel que soit le jour affiché.
static void test_SAI_09_an_hour_is_set_the_same_way_today(void)
{
    for (int day = 0; day < 2; day++) {
        setUp();
        wait(20000);
        tap_day(day);
        if (day) { // Seules les plages choisies montrent leurs heures.
            tap_slot(2, 4);
        }
        scenario_wait(&scenario, 1000);
        place_t start = hour_of_slot(2, false);
        open_dial(start);
        tap_at(dial_hour(dial_center(start), 17));
        play();
        wait(DIAL_DELAY_MS + 3000);
        ASSERT_SPAN(2, 17 * 60, 19 * 60);
        TEST_ASSERT_EQUAL_INT(day, loop.drawn.shown_day);
        wait(SEND_DELAY_MS + 3 * ANSWER_MS);
        schedule_t wanted = schedule_for_day(&loop.state.program, 0);
        TEST_ASSERT_TRUE(schedule_equal(&wanted, &board.plug.schedule));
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

static void test_AFF_01_set_an_hour_without_leaving_the_screen(void)
{
    wait(20000);
    place_t end = hour_of_slot(2, true);
    open_dial(end);
    tap_at(dial_hour(dial_center(end), 20));
    play();
    wait(DIAL_DELAY_MS + 3000);
    ASSERT_SPAN(2, 18 * 60, 20 * 60);
    // L'écran du jour est revenu seul, avec la plage plus longue, dans l'anneau et le semainier.
    TEST_ASSERT_EQUAL_INT(CONTROL_NONE, loop.drawn.control);
    float ring = 7.5f * (float)M_PI / 6;
    TEST_ASSERT_TRUE(paint_is_black(&shown, lroundf(270 + 219 * sinf(ring)), lroundf(440 - 219 * cosf(ring))));
    TEST_ASSERT_TRUE(paint_is_black(&shown, lroundf(54 + 23 * sinf(ring)), lroundf(864 - 23 * cosf(ring))));
}

// Le cadran ---------------------------------------------------------------------------------------------

// Une plage de 14 h à 16 h, à la place de la troisième.
static void start_at_14(void)
{
    setUp();
    loop.state.program.slots[2].span = (span_t){14 * 60, 16 * 60};
    loop.state.plug.accepted = loop.state.program;
    wait(20000);
}

static const int DRAW_MS[] = {20, 150, 250, 600};
#define DRAW_COUNT 4

// 14:00 vers 14:45, puis vers 9:15, d'abord en tapant.
static void test_SAI_10_1_set_an_hour_by_tapping(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        start_at_14();
        board.draw_ms = DRAW_MS[i];
        place_t start = hour_of_slot(2, false), center = dial_center(start);
        open_dial(start);
        tap_at(dial_minutes(center, 45));
        play();
        wait(DIAL_DELAY_MS + 3000);
        ASSERT_SPAN(2, 14 * 60 + 45, 16 * 60);
        open_dial(start);
        tap_at(dial_hour(center, 9));
        tap_at(dial_minutes(center, 15));
        play();
        wait(DIAL_DELAY_MS + 3000);
        ASSERT_SPAN(2, 9 * 60 + 15, 16 * 60);
    }
}

// Les mêmes sans lever le doigt.
static void test_SAI_10_2_set_an_hour_in_one_stroke(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        start_at_14();
        board.draw_ms = DRAW_MS[i];
        place_t start = hour_of_slot(2, false), center = dial_center(start), to = dial_minutes(center, 45);
        static sim_stroke_t stroke;
        sim_stroke_begin(&stroke, start.x, start.y);
        sim_stroke_line(&stroke, center.x, center.y, 300);
        sim_stroke_line(&stroke, to.x, to.y, 300);
        sim_stroke_hold(&stroke, 1500);
        scenario_stroke(&scenario, &stroke);
        play();
        wait(DIAL_DELAY_MS + 3000);
        ASSERT_SPAN(2, 14 * 60 + 45, 16 * 60);
        place_t hour = dial_hour(center, 9);
        to = dial_minutes(center, 15);
        sim_stroke_begin(&stroke, start.x, start.y);
        sim_stroke_hold(&stroke, 300);
        sim_stroke_line(&stroke, center.x, center.y, 200);
        sim_stroke_line(&stroke, hour.x, hour.y, 300);
        sim_stroke_hold(&stroke, 300);
        sim_stroke_line(&stroke, to.x, to.y, 400);
        sim_stroke_hold(&stroke, 1500);
        scenario_stroke(&scenario, &stroke);
        play();
        wait(DIAL_DELAY_MS + 3000);
        ASSERT_SPAN(2, 9 * 60 + 15, 16 * 60);
    }
}

// Du noir plein, et non un point du fond des minutes.
static bool is_filled(place_t place)
{
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if (!paint_is_black(&shown, place.x + dx, place.y + dy)) {
                return false;
            }
        }
    }
    return true;
}

// Ce que montre le cadran, lu dans l'image : la case noire de chaque cercle.
static int minute_shown(place_t center)
{
    int found = MINUTE_NONE, count = 0;
    for (int hour = 0; hour < 24; hour++) {
        place_t cell = around(center, hour % 12 / 12.0f, hour < 12 ? 73 : 121);
        if (paint_is_black(&shown, cell.x, cell.y)) {
            found = hour * 60;
            count++;
        }
    }
    for (int minute = 0; minute < 60; minute += 5) {
        place_t cell = around(center, minute / 60.0f, 166);
        if (is_filled(cell)) {
            found += minute;
            count++;
        }
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(2, count, "Une case par cercle au plus");
    return found;
}

// Des doigts qui glissent et tapent au hasard, sur un écran plus ou moins lent : ce qui est retenu est ce qu'on a vu.
static void check_random_strokes(random_t *random)
{
    start_at_14();
    board.draw_ms = random_between(random, 1, 1000);
    bool end = random_chance(random, 50);
    place_t hour = hour_of_slot(2, end), center = dial_center(hour);
    static sim_stroke_t stroke;
    sim_stroke_begin(&stroke, hour.x, hour.y);
    for (int gesture = random_between(random, 1, 4); gesture > 0; gesture--) {
        for (int lines = random_between(random, 0, 3); lines > 0; lines--) {
            place_t to = around(center, random_between(random, 0, 11) / 12.0f, random_between(random, 0, 240));
            sim_stroke_line(&stroke, to.x, to.y, random_between(random, 30, 800));
            sim_stroke_hold(&stroke, random_between(random, 0, 300));
        }
        scenario_stroke(&scenario, &stroke);
        scenario_wait(&scenario, random_between(random, 0, 300));
        play();
        place_t next = around(center, random_between(random, 0, 11) / 12.0f, random_between(random, 0, 230));
        sim_stroke_begin(&stroke, next.x, next.y);
    }
    wait(1500); // Le temps de finir les dessins, pas de fermer le cadran.
    const control_state_t *dial = &loop.state.control;
    if (dial->kind != CONTROL_DIAL || dial->end != end || board.drawn_at != NEVER) {
        return; // Un geste a touché à côté.
    }
    // Un geste a pu le fermer et le rouvrir, à une autre place.
    int seen = minute_shown((place_t){lroundf(loop.dial.center.x), lroundf(loop.dial.center.y)});
    wait(DIAL_DELAY_MS + 3000);
    span_t span = span_of(2);
    TEST_ASSERT_EQUAL_INT(seen, (end ? span.end : span.start) % DAY_END);
    TEST_ASSERT_TRUE(span_is_valid(span)); // SAI-08
}

static void test_SAI_02_1_the_hour_kept_is_the_one_shown(void)
{
    random_runs(100, check_random_strokes);
}

// Au lever, l'heure retenue est déjà affichée ou en cours de dessin : aucun autre dessin ne suit.
static void test_SAI_02_1_nothing_is_drawn_after_the_lift(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        for (int turn_ms = 200; turn_ms <= 1200; turn_ms += 100) {
            start_at_14();
            board.draw_ms = DRAW_MS[i];
            place_t start = hour_of_slot(2, false), center = dial_center(start), from = dial_minutes(center, 0);
            open_dial(start);
            static sim_stroke_t stroke;
            sim_stroke_begin(&stroke, from.x, from.y);
            sim_stroke_hold(&stroke, 700);
            sim_stroke_turn(&stroke, center.x, center.y, 300, turn_ms);
            scenario_stroke(&scenario, &stroke);
            play();
            int draws = board.draws;
            wait(1900);
            TEST_ASSERT_EQUAL_INT(draws, board.draws);
            TEST_ASSERT_EQUAL_INT(span_of(2).start, 14 * 60); // Encore ouvert : le programme attend.
            TEST_ASSERT_EQUAL_INT(minute_shown(center), loop.state.control.span.start);
        }
    }
}

static void test_SAI_02_2_a_tap_on_the_dial_has_one_effect(void)
{
    start_at_14();
    place_t start = hour_of_slot(2, false), center = dial_center(start);
    open_dial(start);
    play();
    int draws = board.dial_draws;
    tap_at(dial_hour(center, 9));
    play();
    wait(1500);
    TEST_ASSERT_EQUAL_INT(draws + 1, board.dial_draws);
    TEST_ASSERT_EQUAL_INT(9 * 60, minute_shown(center));
}

static void test_SAI_02_3_taps_on_the_dial_count_during_a_drawing(void)
{
    start_at_14();
    board.draw_ms = 1000;
    place_t start = hour_of_slot(2, false), center = dial_center(start);
    open_dial(start);
    tap_at(dial_hour(center, 9)); // Ce dessin commence,
    tap_at(dial_hour(center, 10)); // et ceux-ci l'attendent.
    tap_at(dial_minutes(center, 15));
    play();
    wait(8000);
    ASSERT_SPAN(2, 10 * 60 + 15, 16 * 60);
}

static void test_SAI_07_the_dial_moves_the_other_hour(void)
{
    // Début au-delà de la fin : la durée est gardée.
    start_at_14();
    place_t start = hour_of_slot(2, false);
    open_dial(start);
    tap_at(dial_hour(dial_center(start), 18));
    play();
    wait(DIAL_DELAY_MS + 3000);
    ASSERT_SPAN(2, 18 * 60, 20 * 60);
}

// Le cadran ne montre jamais une heure impossible : il montre celle que la plage reçoit.
static void test_SAI_08_the_dial_shows_the_hour_the_slot_gets(void)
{
    start_at_14();
    place_t start = hour_of_slot(2, false), center = dial_center(start);
    open_dial(start);
    tap_at(dial_hour(center, 23));
    tap_at(dial_minutes(center, 55));
    play();
    wait(1500);
    TEST_ASSERT_EQUAL_INT(23 * 60 + 45, minute_shown(center));
    wait(DIAL_DELAY_MS + 3000);
    ASSERT_SPAN(2, 23 * 60 + 45, 24 * 60);
}

static void test_an_end_at_midnight_is_shown_at_0(void)
{
    start_at_14();
    place_t end = hour_of_slot(2, true), center = dial_center(end);
    open_dial(end);
    tap_at(dial_hour(center, 0));
    play();
    wait(1500);
    TEST_ASSERT_EQUAL_INT(0, minute_shown(center));
    wait(DIAL_DELAY_MS + 3000);
    ASSERT_SPAN(2, 14 * 60, 24 * 60);
}

// Pendant un réglage, rien d'autre ne change à l'écran, même quand la minute passe. Puis tout se met à jour.
static void test_only_the_dial_changes_while_it_is_open(void)
{
    start_at_14();
    wait(30000);
    place_t start = hour_of_slot(2, false), center = dial_center(start), from = dial_minutes(center, 0);
    open_dial(start);
    play();
    static uint8_t before[sizeof(shown_bits)];
    memcpy(before, shown_bits, sizeof(before));
    static sim_stroke_t stroke;
    sim_stroke_begin(&stroke, from.x, from.y);
    sim_stroke_turn(&stroke, center.x, center.y, 180, 1000);
    sim_stroke_hold(&stroke, 15000);
    scenario_stroke(&scenario, &stroke);
    int minute = now().utc / 60;
    play();
    TEST_ASSERT_NOT_EQUAL(minute, now().utc / 60);
    TEST_ASSERT_EQUAL_INT(CONTROL_DIAL, loop.state.control.kind);
    wait(1000);
    int changed = 0;
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            uint8_t mask = 0x80 >> x % 8;
            if ((before[PAGE_BYTES(SCREEN_WIDTH, 1) * y + x / 8] ^ shown_bits[PAGE_BYTES(SCREEN_WIDTH, 1) * y + x / 8]) &
                mask) {
                TEST_ASSERT_LESS_THAN_FLOAT(236, hypotf(x - center.x, y - center.y));
                changed++;
            }
        }
    }
    TEST_ASSERT_GREATER_THAN_INT(0, changed);
    wait(DIAL_DELAY_MS + 3000);
    TEST_ASSERT_EQUAL_INT(CONTROL_NONE, loop.drawn.control);
}

static void test_a_touch_elsewhere_closes_the_dial_and_keeps_the_hour(void)
{
    start_at_14();
    place_t start = hour_of_slot(2, false);
    open_dial(start);
    tap_at(dial_minutes(dial_center(start), 30));
    scenario_wait(&scenario, 1000);
    tap_slot(0, 4);
    play();
    wait(1000);
    TEST_ASSERT_EQUAL_INT(CONTROL_NONE, loop.state.control.kind);
    TEST_ASSERT_FALSE(is_chosen(0, 0)); // Le toucher n'a fait que fermer le cadran.
    ASSERT_SPAN(2, 14 * 60 + 30, 16 * 60);
}

static void test_another_hour_opens_at_once(void)
{
    start_at_14();
    tap_slot(0, 4);
    scenario_wait(&scenario, 2000);
    place_t start = hour_of_slot(2, false), other = hour_of_slot(0, true);
    open_dial(start);
    tap_at(dial_minutes(dial_center(start), 30));
    scenario_wait(&scenario, 1000);
    open_dial(other);
    play();
    TEST_ASSERT_EQUAL_INT(CONTROL_DIAL, loop.state.control.kind);
    TEST_ASSERT_EQUAL_INT(8 * 60, minute_shown(dial_center(other)));
    ASSERT_SPAN(2, 14 * 60 + 30, 16 * 60);
    tap_at(dial_hour(dial_center(other), 10));
    play();
    wait(DIAL_DELAY_MS + 3000);
    ASSERT_SPAN(0, 7 * 60, 10 * 60);
}

static void test_the_dial_closes_some_time_after_the_last_drawing(void)
{
    start_at_14();
    tap_at(hour_of_slot(2, false));
    play();
    while (board.drawn_at != NEVER) {
        wait(10);
    }
    wait(DIAL_DELAY_MS - 50);
    TEST_ASSERT_EQUAL_INT(CONTROL_DIAL, loop.state.control.kind);
    wait(100);
    TEST_ASSERT_EQUAL_INT(CONTROL_NONE, loop.state.control.kind);
}

// Les autres parcours -------------------------------------------------------------------------------------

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

// Un effet immédiat, au doigt ----------------------------------------------------------------------------

// Le trait du bandeau, et le cadre de son bouton.
static bool band_shows(void)
{
    return paint_is_black(&shown, 20, 866) && paint_is_black(&shown, 530, 866) && paint_is_black(&shown, 400, 915);
}

static void tap_undo(void)
{
    scenario_tap(&scenario, 459, 915);
}

// À 12:00, avancer le début d'Objectif à 11 h allume la prise. Puis régler la fin de Tigre, de l'autre côté de l'anneau, sans
// attendre que le cadran se ferme.
static void set_two_hours_in_a_row(void)
{
    start_at_14();
    place_t start = hour_of_slot(2, false), end = hour_of_slot(0, true);
    tap_slot(0, 4);
    scenario_wait(&scenario, 1000);
    open_dial(start);
    tap_at(dial_hour(dial_center(start), 11));
    scenario_wait(&scenario, 1200);
    open_dial(end);
    tap_at(dial_hour(dial_center(end), 9));
    play();
}

static void test_SAI_11_5_the_band_waits_for_the_end_of_the_dial(void)
{
    set_two_hours_in_a_row();
    TEST_ASSERT_FALSE(band_shows());
    wait(DIAL_DELAY_MS + 1500);
    ASSERT_SPAN(0, 7 * 60, 9 * 60);
    ASSERT_SPAN(2, 11 * 60, 16 * 60);
    TEST_ASSERT_TRUE(band_shows());
    TEST_ASSERT_FALSE(board.plug.on);
    wait(SEND_DELAY_MS + 2 * ANSWER_MS);
    TEST_ASSERT_TRUE(board.plug.on);
    TEST_ASSERT_FALSE(band_shows());
    TEST_ASSERT_EQUAL_INT(CENTER_TEXT_PLUG_ON, loop.drawn.center_text);
}

static void test_SAI_11_5_undo_by_finger(void)
{
    set_two_hours_in_a_row();
    wait(DIAL_DELAY_MS + 1500);
    tap_undo();
    play();
    wait(1500);
    ASSERT_SPAN(0, 7 * 60, 8 * 60);
    ASSERT_SPAN(2, 11 * 60, 16 * 60);
    TEST_ASSERT_TRUE(band_shows()); // La prise doit encore s'allumer.
    tap_undo();
    play();
    wait(1500);
    ASSERT_SPAN(2, 14 * 60, 16 * 60);
    TEST_ASSERT_FALSE(band_shows());
    wait(SEND_DELAY_MS + 2 * ANSWER_MS);
    TEST_ASSERT_FALSE(board.plug.on);
}

// À côté du bouton, le bandeau se ferme, sans changer le jour caché dessous. Ailleurs, le toucher garde son effet.
static void test_a_touch_closes_the_band(void)
{
    for (int on_the_band = 0; on_the_band < 2; on_the_band++) {
        set_two_hours_in_a_row();
        wait(DIAL_DELAY_MS + 1500);
        if (on_the_band) {
            scenario_tap(&scenario, 200, 915);
        } else {
            tap_slot(1, 4);
        }
        play();
        wait(1500);
        TEST_ASSERT_FALSE(band_shows());
        TEST_ASSERT_EQUAL_INT(0, loop.drawn.shown_day);
        TEST_ASSERT_EQUAL(!on_the_band, is_chosen(1, 0));
    }
}

// La feuille, au doigt ------------------------------------------------------------------------------------

enum { ROW_UNDO, ROW_REDO, ROW_PLUG, ROW_LOCK };

static void press_row(int row)
{
    scenario_tap(&scenario, 459, 702 + 70 * row);
}

static void turn_wheel(scenario_wheel_t wheel)
{
    scenario_wheel(&scenario, wheel);
}

static bool sheet_shows(void)
{
    return paint_is_black(&shown, 20, 546) && paint_is_black(&shown, 530, 546);
}

static void open_sheet(void)
{
    turn_wheel(SCENARIO_WHEEL_UP);
    play();
    wait(1000);
    TEST_ASSERT_TRUE(sheet_shows());
}

// Trois plages choisies, et la prise a répondu. La boucle est au repos.
static void choose_three(void)
{
    wait(20000);
    for (int i = 0; i < 4; i++) {
        if (i != 2) {
            tap_slot(i, 4);
        }
    }
    play();
    wait(20000);
}

// Un appui pendant le dessin ne vaut pas pour l'action que personne n'a encore vue.
static void check_fast_presses(int row)
{
    choose_three();
    open_sheet();
    for (int i = 0; row == ROW_REDO && i < 3; i++) {
        press_row(ROW_UNDO);
        scenario_wait(&scenario, 1000);
    }
    play();
    int count = loop.state.history.done, step = row == ROW_UNDO ? -1 : 1;
    press_row(row);
    scenario_wait(&scenario, 100);
    press_row(row);
    play();
    TEST_ASSERT_NOT_EQUAL_INT64(NEVER, board.drawn_at); // Le dessin dure encore.
    TEST_ASSERT_EQUAL_INT(count + step, loop.state.history.done);
    wait(1000);
    press_row(row);
    play();
    TEST_ASSERT_EQUAL_INT(count + 2 * step, loop.state.history.done);
}

static void test_SAI_04_7_a_press_during_a_drawing_is_ignored(void)
{
    check_fast_presses(ROW_UNDO);
}

static void test_SAI_12_7_a_press_during_a_drawing_is_ignored(void)
{
    check_fast_presses(ROW_REDO);
}

// La minute se redessine, le texte de l'annulation ne change pas : l'appui compte.
static void test_SAI_04_7_a_drawing_of_something_else_loses_no_press(void)
{
    choose_three();
    open_sheet();
    int count = loop.state.history.done;
    int day = loop.drawn.shown_day;
    scenario_tap(&scenario, 54 + 72 * (day ? 0 : 3), 592);
    scenario_wait(&scenario, 100);
    press_row(ROW_UNDO);
    play();
    TEST_ASSERT_NOT_EQUAL_INT64(NEVER, board.drawn_at);
    TEST_ASSERT_EQUAL_INT(count - 1, loop.state.history.done);
}

static void test_SAI_04_1_undo_reaches_the_plug(void)
{
    schedule_t before = board.plug.schedule;
    choose_three();
    TEST_ASSERT_FALSE(schedule_equal(&before, &board.plug.schedule));
    open_sheet();
    for (int i = 0; i < 3; i++) {
        press_row(ROW_UNDO);
        scenario_wait(&scenario, 1000);
    }
    play();
    wait(20000);
    TEST_ASSERT_TRUE(schedule_equal(&before, &board.plug.schedule));
}

static void test_EXE_05_a_double_press_gives_one_exchange(void)
{
    wait(20000);
    open_sheet();
    int exchanges = board.exchanges;
    press_row(ROW_PLUG);
    press_row(ROW_PLUG);
    play();
    wait(20000);
    TEST_ASSERT_TRUE(board.plug.on);
    TEST_ASSERT_EQUAL_INT(exchanges + 1, board.exchanges);
    press_row(ROW_PLUG);
    play();
    wait(20000);
    TEST_ASSERT_FALSE(board.plug.on);
}

static void test_AFF_15_7_the_hour_ends_with_the_sheet_open(void)
{
    wait(20000);
    open_sheet();
    press_row(ROW_PLUG);
    play();
    wait(20000);
    TEST_ASSERT_TRUE(board.plug.on);
    for (int minute = 0; minute < 61; minute++) { // Un appui par minute garde l'écran déverrouillé.
        scenario_tap(&scenario, 54, 592);
        play();
        wait(MINUTE_MS);
    }
    fake_plug_advance(&board.plug, now().utc);
    TEST_ASSERT_FALSE(board.plug.on);
    TEST_ASSERT_TRUE(sheet_shows());
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_OFF, loop.drawn.plug_line);
    TEST_ASSERT_EQUAL_INT(BUTTON_TURN_ON, loop.drawn.plug_button);
}

// La prise a été allumée à son bouton, et répond pendant que le doigt règle une heure.
static void test_AFF_15_6_the_sheet_opens_under_the_finger(void)
{
    fake_plug_press(&board.plug);
    wait(700); // Le premier dessin.
    place_t start = hour_of_slot(2, false); // Objectif.
    tap_at(start);
    scenario_wait(&scenario, 700);
    place_t hour = dial_hour(dial_center(start), 17);
    static sim_stroke_t stroke;
    sim_stroke_begin(&stroke, hour.x, hour.y);
    sim_stroke_hold(&stroke, 4000);
    sim_stroke_line(&stroke, 459, 842, 500); // La réponse est arrivée. Le doigt glisse sur un bouton de la feuille.
    scenario_stroke(&scenario, &stroke);
    int exchanges = board.exchanges;
    play();
    wait(2000);
    TEST_ASSERT_TRUE(sheet_shows());
    TEST_ASSERT_EQUAL_INT(17 * 60, span_of(2).start);
    TEST_ASSERT_TRUE(board.plug.on);
    TEST_ASSERT_LESS_OR_EQUAL_INT(exchanges + 1, board.exchanges);
    TEST_ASSERT_TRUE(loop.state.screen.unlocked);
}

// Le doigt touche ce qu'il voit : l'écran d'avant la molette, tant que l'autre n'est pas dessiné.
static void test_SAI_02_a_touch_just_before_the_sheet_moves(void)
{
    wait(20000);
    program_t before = loop.state.program;
    turn_wheel(SCENARIO_WHEEL_UP);
    scenario_wait(&scenario, 100);
    tap_slot(3, 4); // Ce nom est encore affiché, là où viendra un bouton.
    play();
    wait(1000);
    TEST_ASSERT_TRUE(sheet_shows());
    TEST_ASSERT_TRUE(program_equal(&before, &loop.state.program));
    TEST_ASSERT_TRUE(loop.state.screen.unlocked);
    int exchanges = board.exchanges;
    turn_wheel(SCENARIO_WHEEL_DOWN);
    scenario_wait(&scenario, 100);
    press_row(ROW_PLUG);
    play();
    wait(20000);
    TEST_ASSERT_FALSE(sheet_shows());
    TEST_ASSERT_TRUE(program_equal(&before, &loop.state.program));
    TEST_ASSERT_EQUAL_INT(exchanges, board.exchanges);
    TEST_ASSERT_FALSE(board.plug.on);
}

static void test_AFF_16_lock_by_finger(void)
{
    wait(20000);
    open_sheet();
    press_row(ROW_LOCK);
    play();
    wait(1000);
    TEST_ASSERT_FALSE(loop.state.screen.unlocked);
    TEST_ASSERT_FALSE(sheet_shows());
    TEST_ASSERT_GREATER_THAN_INT(0, board.sleeps);
}

// Les plages saisies ailleurs qu'à l'écran ------------------------------------------------------------

static slot_result_t request_change(action_type_t type, slot_request_t request)
{
    int answers = console.answers;
    console.request = request;
    console.has_request = true;
    post((action_t){.type = type});
    wait(0);
    TEST_ASSERT_EQUAL_INT(answers + 1, console.answers);
    return console.result;
}

static void test_PLG_06_slots_are_changed_from_another_task(void)
{
    wait(20000);
    slot_request_t add = {.name = "Balai", .span = {12 * 60, 13 * 60}};
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_BUSY, request_change(ACTION_SLOT_ADDED, add)); // Sans mode technique.
    post((action_t){.type = ACTION_MODE_STARTED, .mode = MODE_ENTRY});
    wait(5000);
    TEST_ASSERT_EQUAL_INT(MODE_ENTRY, console.mode);
    TEST_ASSERT_EQUAL_INT(4, console.program.count);

    int exchanges = board.exchanges, saves = board.saves;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, request_change(ACTION_SLOT_ADDED, add));
    TEST_ASSERT_EQUAL_STRING("Balai", console.program.slots[4].name); // Celui qui saisit relit aussitôt le programme.
    TEST_ASSERT_EQUAL_INT(saves + 1, board.saves);
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_TAKEN, request_change(ACTION_SLOT_RENAMED, (slot_request_t){.slot = 0, .name = "Balai"}));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_WIDE,
                          request_change(ACTION_SLOT_RENAMED, (slot_request_t){.slot = 0, .name = "Mmmmmmmmmmmmmmmmmmmm"}));
    TEST_ASSERT_EQUAL_INT(SLOT_OK, request_change(ACTION_SLOT_REMOVED, (slot_request_t){.slot = 1}));
    TEST_ASSERT_EQUAL_INT(4, console.program.count);
    TEST_ASSERT_EQUAL_INT(exchanges, board.exchanges); // Un seul échange, à la fin de la saisie.
    post((action_t){.type = ACTION_MODE_ENDED});
    wait(20000);
    TEST_ASSERT_EQUAL_INT(exchanges + 1, board.exchanges);
    TEST_ASSERT_EQUAL_INT(MODE_NONE, console.mode);
}

static void test_a_slot_action_without_request_does_nothing(void)
{
    wait(20000);
    post((action_t){.type = ACTION_SLOT_REMOVED});
    wait(1000);
    TEST_ASSERT_EQUAL_INT(0, console.answers);
    TEST_ASSERT_EQUAL_INT(4, loop.state.program.count);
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

static void test_PLG_05_an_unreadable_state_is_noted(void)
{
    wait(20000);
    start = (main_loop_start_t){.saved_is_unreadable = true, .clock_known = true, .charge = 80, .cause = ACTION_WOKEN_BY_WHEEL};
    int exchanges = board.exchanges;
    loop_init(&loop, &functions, page_bits);
    loop_start(&loop, &start);
    wait(20000);
    TEST_ASSERT_EQUAL_INT(1, board.written_count);
    TEST_ASSERT_EQUAL_INT(JOURNAL_ERROR, board.written[0].event.kind);
    program_t examples = program_new();
    TEST_ASSERT_TRUE(program_equal(&examples, &loop.state.program));
    TEST_ASSERT_EQUAL_INT(BAND_LOST, app_view(&loop.state).band);
    // Aucune prise en service : seul le serveur de temps peut être lu.
    TEST_ASSERT_TRUE(board.exchanges == exchanges || !board.request.plug);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_SAI_01_one_tap_chooses_or_removes_each_slot);
    RUN_TEST(test_SAI_09_today_is_chosen_like_any_other_day);
    RUN_TEST(test_SAI_09_an_hour_is_set_the_same_way_today);
    RUN_TEST(test_AFF_01_set_an_hour_without_leaving_the_screen);
    RUN_TEST(test_SAI_10_1_set_an_hour_by_tapping);
    RUN_TEST(test_SAI_10_2_set_an_hour_in_one_stroke);
    RUN_TEST(test_SAI_02_1_the_hour_kept_is_the_one_shown);
    RUN_TEST(test_SAI_02_1_nothing_is_drawn_after_the_lift);
    RUN_TEST(test_SAI_02_2_a_tap_on_the_dial_has_one_effect);
    RUN_TEST(test_SAI_02_3_taps_on_the_dial_count_during_a_drawing);
    RUN_TEST(test_SAI_07_the_dial_moves_the_other_hour);
    RUN_TEST(test_SAI_08_the_dial_shows_the_hour_the_slot_gets);
    RUN_TEST(test_an_end_at_midnight_is_shown_at_0);
    RUN_TEST(test_only_the_dial_changes_while_it_is_open);
    RUN_TEST(test_a_touch_elsewhere_closes_the_dial_and_keeps_the_hour);
    RUN_TEST(test_another_hour_opens_at_once);
    RUN_TEST(test_the_dial_closes_some_time_after_the_last_drawing);
    RUN_TEST(test_AFF_01_choose_and_check_without_leaving_the_screen);
    RUN_TEST(test_SAI_05_a_tap_has_the_same_effect_during_an_exchange);
    RUN_TEST(test_quick_taps_are_all_kept_when_the_screen_is_very_slow);
    RUN_TEST(test_a_tap_is_read_on_the_screen_the_user_sees);
    RUN_TEST(test_a_touch_before_the_first_screen_does_nothing);
    RUN_TEST(test_the_hour_advances_every_minute_alone);
    RUN_TEST(test_the_locked_screen_is_drawn_once_then_sleeps);
    RUN_TEST(test_a_failed_save_is_tried_again_once_at_a_time);
    RUN_TEST(test_the_choices_reach_the_plug);
    RUN_TEST(test_SAI_11_5_the_band_waits_for_the_end_of_the_dial);
    RUN_TEST(test_SAI_11_5_undo_by_finger);
    RUN_TEST(test_a_touch_closes_the_band);
    RUN_TEST(test_SAI_04_7_a_press_during_a_drawing_is_ignored);
    RUN_TEST(test_SAI_12_7_a_press_during_a_drawing_is_ignored);
    RUN_TEST(test_SAI_04_7_a_drawing_of_something_else_loses_no_press);
    RUN_TEST(test_SAI_04_1_undo_reaches_the_plug);
    RUN_TEST(test_EXE_05_a_double_press_gives_one_exchange);
    RUN_TEST(test_AFF_15_7_the_hour_ends_with_the_sheet_open);
    RUN_TEST(test_AFF_15_6_the_sheet_opens_under_the_finger);
    RUN_TEST(test_SAI_02_a_touch_just_before_the_sheet_moves);
    RUN_TEST(test_AFF_16_lock_by_finger);
    RUN_TEST(test_JRN_01_an_event_is_written_once_the_screen_is_drawn);
    RUN_TEST(test_JRN_01_1_a_periodic_wake_up_is_noted);
    RUN_TEST(test_JRN_01_2_a_failed_save_is_noted);
    RUN_TEST(test_PLG_05_an_unreadable_state_is_noted);
    RUN_TEST(test_PLG_06_slots_are_changed_from_another_task);
    RUN_TEST(test_a_slot_action_without_request_does_nothing);
    return UNITY_END();
}
