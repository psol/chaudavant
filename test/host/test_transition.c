// SPDX-License-Identifier: MPL-2.0
// Les transitions, une règle de specs/state_machine.md à la fois. test_transition_table.c essaie le reste.
#include <string.h>

#include "app_scene.h"
#include "local_time.h"
#include "plug_check.h"
#include "sim_clock.h"
#include "unity.h"

// Réveillé par l'utilisateur, prise conforme, confirmation passée.
static void wake_and_settle(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    scene_wait(CONFIRMATION_MS);
    TEST_ASSERT_EQUAL_INT(EXCHANGE_NONE, scene.state.exchange.phase);
}

static bool active(int slot, int day)
{
    return slot_is_active(&scene.state.program, slot, day);
}

static span_t span(int slot)
{
    return scene.state.program.slots[slot].span;
}

#define ASSERT_PHASE(expected) TEST_ASSERT_EQUAL_INT(expected, scene.state.exchange.phase)
#define ASSERT_CONTROL(expected) TEST_ASSERT_EQUAL_INT(expected, scene.state.control.kind)

void setUp(void)
{
    scene_init();
    wake_and_settle();
}

void tearDown(void)
{
}

// Écran ------------------------------------------------------------------------------------------------

static void test_wheel_unlocks_without_opening_the_sheet(void)
{
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    TEST_ASSERT_TRUE(scene.effects.sleep);
    scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_TRUE(scene.state.screen.unlocked);
    TEST_ASSERT_TRUE(scene.effects.start_exchange);
    ASSERT_CONTROL(CONTROL_NONE);
}

static void test_screen_locks_two_minutes_after_the_last_gesture(void)
{
    scene_touch_day(2);
    scene_wait(LOCK_DELAY_MS - 1);
    TEST_ASSERT_TRUE(scene.state.screen.unlocked);
    scene_wait(1);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    TEST_ASSERT_EQUAL_INT(DAY_AUTOMATIC, scene.state.chosen_day);
}

static void test_a_finger_left_on_the_screen_does_not_prevent_sleep(void)
{
    scene_do((action_t){.type = ACTION_HOUR, .slot = MUSIQUE});
    ASSERT_CONTROL(CONTROL_DIAL);
    scene_wait(LOCK_DELAY_MS - 1);
    ASSERT_CONTROL(CONTROL_DIAL); // Le doigt posé suspend ce délai.
    scene_wait(1);
    TEST_ASSERT_TRUE(scene.effects.sleep);
}

static void test_lock_button_works_only_in_the_sheet(void)
{
    scene_touch_button(BUTTON_LOCK);
    TEST_ASSERT_TRUE(scene.state.screen.unlocked);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_LOCK);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    ASSERT_CONTROL(CONTROL_NONE);
}

// Cadran -----------------------------------------------------------------------------------------------

static void test_dial_keeps_the_hour_however_it_closes(void)
{
    enum { TIMEOUT, ELSEWHERE, OTHER_HOUR, LOCK, SHEET, CASE_COUNT };
    for (int way = 0; way < CASE_COUNT; way++) {
        scene_init();
        if (way == SHEET) { // Allumée au bouton : la feuille s'ouvre à la fin de l'échange du réveil.
            scene_press_plug_button();
            scene_wake(ACTION_WOKEN_BY_WHEEL);
        } else {
            wake_and_settle();
        }
        scene_touch_hour(MUSIQUE, false);
        scene_turn_dial(AT(18, 30));
        TEST_ASSERT_EQUAL_INT(AT(18, 0), span(MUSIQUE).start); // Le programme attend la fermeture.
        if (way == TIMEOUT) {
            scene_wait(DIAL_DELAY_MS - 1);
            ASSERT_CONTROL(CONTROL_DIAL);
            scene_wait(1);
        } else if (way == ELSEWHERE) {
            scene_do_type(ACTION_ELSEWHERE);
        } else if (way == OTHER_HOUR) {
            scene_touch_hour(TIGRE, true);
        } else if (way == LOCK) {
            // Le doigt posé suspend la fermeture, jusqu'au verrouillage.
            scene_do_type(ACTION_DIAL);
            scene_wait(LOCK_DELAY_MS);
            TEST_ASSERT_TRUE(scene.effects.start_exchange); // Fermé, changé et envoyé en une seule action.
        } else {
            scene_answer();
        }
        ASSERT_CONTROL(way == OTHER_HOUR ? CONTROL_DIAL : way == SHEET ? CONTROL_SHEET : CONTROL_NONE);
        TEST_ASSERT_EQUAL_INT(AT(18, 30), span(MUSIQUE).start);
        TEST_ASSERT_EQUAL_INT(AT(19, 0), span(MUSIQUE).end);
    }
}

static void test_dial_waits_for_the_last_drawing(void)
{
    scene_touch_hour(MUSIQUE, false);
    scene_wait(500);
    scene_do_type(ACTION_SCREEN_DRAWN);
    scene_wait(DIAL_DELAY_MS - 1);
    ASSERT_CONTROL(CONTROL_DIAL);
    scene_wait(1);
    ASSERT_CONTROL(CONTROL_NONE);
}

// Un appui court, lu pendant un dessin : son heure s'affiche après le lever, et le cadran se ferme quand même.
static void test_an_hour_shown_after_the_lift_does_not_hold_the_dial_open(void)
{
    scene_touch_hour(MUSIQUE, false);
    scene_do_type(ACTION_DIAL);
    scene_do_type(ACTION_LIFT);
    scene_do((action_t){.type = ACTION_DIAL_SHOWN, .minute = AT(18, 30)});
    scene_wait(DIAL_DELAY_MS);
    ASSERT_CONTROL(CONTROL_NONE);
    TEST_ASSERT_EQUAL_INT(AT(18, 30), span(MUSIQUE).start);
}

// Le doigt qui a ouvert le cadran règle l'heure sans se lever : rien d'autre à attendre de lui.
static void test_the_dial_closes_sooner_after_a_slide(void)
{
    const action_t OPEN = {.type = ACTION_HOUR, .slot = MUSIQUE};
    const action_t SHOWN = {.type = ACTION_DIAL_SHOWN, .minute = AT(18, 30)};
    for (int corrected = 0; corrected < 2; corrected++) {
        wake_and_settle();
        scene_do(OPEN);
        scene_do_type(ACTION_SCREEN_DRAWN);
        scene_do(SHOWN);
        scene_wait(DIAL_DELAY_MS); // Posé, il garde le cadran ouvert.
        scene_do_type(ACTION_LIFT);
        scene_do_type(ACTION_SCREEN_DRAWN);
        if (corrected) { // Un appui pour corriger : on prend de nouveau son temps.
            scene_do_type(ACTION_DIAL);
            scene_do_type(ACTION_LIFT);
        }
        scene_wait(DIAL_SLIDE_DELAY_MS - 1);
        ASSERT_CONTROL(CONTROL_DIAL);
        scene_wait(1);
        ASSERT_CONTROL(corrected ? CONTROL_DIAL : CONTROL_NONE);
        scene_wait(DIAL_DELAY_MS);
        ASSERT_CONTROL(CONTROL_NONE);
        TEST_ASSERT_EQUAL_INT(AT(18, 30), span(MUSIQUE).start);
    }
}

static void test_a_long_press_that_sets_nothing_is_a_tap(void)
{
    scene_do((action_t){.type = ACTION_HOUR, .slot = MUSIQUE});
    scene_wait(2000);
    scene_do_type(ACTION_LIFT);
    scene_wait(DIAL_DELAY_MS - 1);
    ASSERT_CONTROL(CONTROL_DIAL);
    scene_wait(1);
    ASSERT_CONTROL(CONTROL_NONE);
}

static void test_closing_the_dial_uses_the_touch(void)
{
    scene_touch_hour(MUSIQUE, false);
    scene_touch_slot(LONG);
    ASSERT_CONTROL(CONTROL_NONE);
    TEST_ASSERT_FALSE(active(LONG, 0));
    scene_touch_hour(MUSIQUE, false);
    scene_touch_day(3);
    TEST_ASSERT_EQUAL_INT(0, app_shown_day(&scene.state));
}

static void test_dial_moves_both_hours_from_the_initial_ones(void)
{
    scene_touch_hour(MUSIQUE, false);
    scene_turn_dial(AT(20, 0));
    scene_do_type(ACTION_DIAL); // Le centre ne règle rien.
    scene_do_type(ACTION_LIFT);
    TEST_ASSERT_EQUAL_INT(AT(21, 0), scene.state.control.span.end);
    scene_turn_dial(AT(18, 30));
    scene_wait(DIAL_DELAY_MS);
    TEST_ASSERT_EQUAL_INT(AT(18, 30), span(MUSIQUE).start);
    TEST_ASSERT_EQUAL_INT(AT(19, 0), span(MUSIQUE).end);
}

static void test_dial_stays_open_when_the_plug_becomes_unreachable(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_touch_hour(MUSIQUE, false);
    scene_turn_dial(AT(18, 30));
    scene_fail(false);
    ASSERT_CONTROL(CONTROL_DIAL);
    scene_wait(DIAL_DELAY_MS);
    ASSERT_CONTROL(CONTROL_NONE);
    TEST_ASSERT_EQUAL_INT(AT(18, 30), span(MUSIQUE).start);
    ASSERT_PHASE(EXCHANGE_NONE); // Gardé, sans envoi.
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_TRUE(scene.request.correct_unexplained);
    scene_answer();
    TEST_ASSERT_TRUE(program_equal(&scene.state.program, &scene.state.plug.accepted));
}

// Feuille ouverte seule ---------------------------------------------------------------------------------

static void test_sheet_opens_by_itself_only_after_waking_up(void)
{
    scene_press_plug_button();
    wake_and_settle();
    ASSERT_CONTROL(CONTROL_SHEET);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_ON_BY_HAND, scene_view().plug_line);
    scene_do_type(ACTION_WHEEL_DOWN);
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    ASSERT_CONTROL(CONTROL_NONE); // Fermée, elle ne revient pas seule.
}

static void test_sheet_does_not_open_by_itself_with_a_problem(void)
{
    scene_press_plug_button();
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    scene_answer();
    ASSERT_CONTROL(CONTROL_NONE);
    TEST_ASSERT_EQUAL_INT(BAND_BATTERY, scene_view().band);
}

static void test_waking_up_during_a_periodic_exchange(void)
{
    scene_press_plug_button();
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    int number = scene.request.number;
    scene_do_type(ACTION_WHEEL_DOWN);
    TEST_ASSERT_FALSE(scene.effects.start_exchange);
    TEST_ASSERT_EQUAL_UINT32(number, scene.state.exchange.number);
    scene_answer();
    ASSERT_CONTROL(CONTROL_SHEET);
}

// Programme et jour choisi -------------------------------------------------------------------------------

static void test_two_fast_touches_choose_a_slot_for_the_new_day(void)
{
    scene_do((action_t){.type = ACTION_DAY, .day = 3});
    scene_do((action_t){.type = ACTION_SLOT, .slot = LONG}); // Avant que l'écran montre ce jour.
    TEST_ASSERT_TRUE(active(LONG, 3));
    TEST_ASSERT_FALSE(active(LONG, 0));
}

static void test_touching_a_slot_fixes_the_shown_day(void)
{
    scene_touch_slot(LONG);
    TEST_ASSERT_EQUAL_INT(0, scene.state.chosen_day);
    // Tout est fini à 19:00, mais le jour choisi reste jusqu'au verrouillage.
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_EQUAL_INT(DAY_AUTOMATIC, scene.state.chosen_day);
}

static void test_a_chosen_day_keeps_its_date_at_midnight(void)
{
    const int BEFORE[] = {DAY_AUTOMATIC, 0, 1, 6}, AFTER[] = {DAY_AUTOMATIC, 0, 0, 5};
    for (int i = 0; i < 4; i++) {
        scene_init();
        scene.now.utc = sim_paris_ms(2027, 1, 13, 23, 59, 30) / 1000;
        scene_wake(ACTION_WOKEN_BY_WHEEL);
        scene_answer();
        if (BEFORE[i] != DAY_AUTOMATIC) {
            scene_touch_day(BEFORE[i]);
        }
        scene_touch_slot(LONG); // Choisit le jour affiché.
        scene_touch_slot(LONG);
        if (BEFORE[i] == DAY_AUTOMATIC) {
            scene.state.chosen_day = DAY_AUTOMATIC;
        }
        scene_wait(29000);
        TEST_ASSERT_EQUAL_INT(BEFORE[i], scene.state.chosen_day);
        TEST_ASSERT_EQUAL_INT(CHANGE_ACTIVE, history_to_undo(&scene.state.history).kind);
        scene_wait(1000);
        TEST_ASSERT_EQUAL_INT(AFTER[i], scene.state.chosen_day);
        TEST_ASSERT_EQUAL_INT(CHANGE_NONE, history_to_undo(&scene.state.history).kind);
    }
}

static void test_the_day_changes_with_the_plug(void)
{
    TEST_ASSERT_EQUAL_INT(0, app_shown_day(&scene.state));
    scene_wait_until(19, 1);
    TEST_ASSERT_EQUAL_INT(0, app_shown_day(&scene.state)); // Pas avant que la prise ait répondu.
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_EQUAL_INT(0, app_shown_day(&scene.state));
    scene_answer();
    TEST_ASSERT_EQUAL_INT(1, app_shown_day(&scene.state));
}

static void test_undo_and_redo_show_the_day_of_the_change(void)
{
    program_t before = scene.state.program;
    scene_touch_day(3);
    scene_touch_slot(TIGRE);
    program_t after = scene.state.program;
    scene_touch_day(1);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_TRUE(program_equal(&before, &scene.state.program));
    TEST_ASSERT_EQUAL_INT(3, app_shown_day(&scene.state));
    scene_touch_day(1);
    scene_touch_button(BUTTON_REDO);
    TEST_ASSERT_TRUE(program_equal(&after, &scene.state.program));
    TEST_ASSERT_EQUAL_INT(3, app_shown_day(&scene.state));
    scene_touch_button(BUTTON_REDO); // Plus rien à rétablir.
    TEST_ASSERT_TRUE(program_equal(&after, &scene.state.program));
}

static void test_undoing_an_hour_shows_a_day_where_the_slot_is_chosen(void)
{
    scene_touch_day(4);
    scene_touch_slot(LONG);
    scene_touch_hour(LONG, false);
    scene_turn_dial(AT(15, 30));
    scene_wait(DIAL_DELAY_MS);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_day(1);
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_EQUAL_INT(AT(15, 0), span(LONG).start);
    TEST_ASSERT_EQUAL_INT(4, app_shown_day(&scene.state));
}

static void test_a_new_change_forgets_what_could_be_redone(void)
{
    history_t history = {0};
    program_t program = scene.state.program;
    for (int i = 0; i < HISTORY_SIZE + 3; i++) {
        history_add(&history, (change_t){.kind = CHANGE_ACTIVE, .slot = LONG, .day = i % DAY_COUNT, .active = true});
    }
    TEST_ASSERT_EQUAL_INT(HISTORY_SIZE, history.count);
    for (int i = HISTORY_SIZE + 2; i >= 3; i--) {
        TEST_ASSERT_EQUAL_INT(i % DAY_COUNT, history_undo(&history, history_to_undo(&history).number, &program).day);
    }
    TEST_ASSERT_EQUAL_INT(CHANGE_NONE, history_undo(&history, history_to_undo(&history).number, &program).kind);
    history_redo(&history, history_to_redo(&history).number, &program);
    history_add(&history, (change_t){.kind = CHANGE_ACTIVE, .slot = TIGRE});
    TEST_ASSERT_EQUAL_INT(CHANGE_NONE, history_to_redo(&history).kind);
    TEST_ASSERT_EQUAL_INT(2, history.count);
}

// Échange ----------------------------------------------------------------------------------------------

static void test_SAI_03_changes_are_sent_once_without_confirmation(void)
{
    int before = scene.exchanges;
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS - 1);
    scene_touch_slot(OBJECTIF);
    scene_wait(SEND_DELAY_MS - 1);
    ASSERT_PHASE(EXCHANGE_WAITING);
    TEST_ASSERT_EQUAL_INT(before, scene.exchanges);
    scene_wait(1);
    TEST_ASSERT_EQUAL_INT(before + 1, scene.exchanges);
    TEST_ASSERT_TRUE(slot_is_active(&scene.request.program, LONG, 0));
    TEST_ASSERT_TRUE(slot_is_active(&scene.request.program, OBJECTIF, 0));
    scene_answer();
    scene_wait(CONFIRMATION_MS);
    TEST_ASSERT_EQUAL_INT(before + 1, scene.exchanges);
    // Une heure et un choix, puis plus aucun geste : tout part, en un seul envoi.
    scene_touch_hour(LONG, false);
    scene_turn_dial(AT(15, 30));
    scene_do_type(ACTION_ELSEWHERE);
    scene_touch_slot(TIGRE);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(before + 2, scene.exchanges);
    TEST_ASSERT_EQUAL_INT(AT(15, 30), scene.request.program.slots[LONG].span.start);
    TEST_ASSERT_FALSE(slot_is_active(&scene.request.program, TIGRE, 0));
}

static void test_nothing_is_sent_while_the_dial_is_open(void)
{
    scene_touch_slot(LONG);
    scene_do((action_t){.type = ACTION_HOUR, .slot = LONG});
    scene_wait(SEND_DELAY_MS * 2);
    ASSERT_PHASE(EXCHANGE_WAITING);
    scene_do_type(ACTION_LIFT);
    scene_wait(DIAL_DELAY_MS);
    ASSERT_PHASE(EXCHANGE_RUNNING); // Heure inchangée : l'attente est déjà finie.
}

static void test_a_change_during_an_exchange_is_sent_next(void)
{
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS);
    scene_touch_slot(OBJECTIF);
    scene_answer();
    ASSERT_PHASE(EXCHANGE_WAITING);
    scene_wait(SEND_DELAY_MS);
    TEST_ASSERT_TRUE(slot_is_active(&scene.request.program, OBJECTIF, 0));
    scene_answer();
    ASSERT_PHASE(EXCHANGE_CONFIRMED);
    TEST_ASSERT_TRUE(scene.plug.on);
}

static void test_locking_sends_at_once(void)
{
    scene_touch_slot(LONG);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_LOCK);
    TEST_ASSERT_TRUE(scene.effects.start_exchange);
    TEST_ASSERT_FALSE(scene.effects.sleep);
    scene_answer();
    ASSERT_PHASE(EXCHANGE_NONE);
    TEST_ASSERT_TRUE(scene.effects.sleep);
}

static void test_old_answers_are_ignored(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    uint32_t old = scene.request.number + 7;
    scene_do((action_t){.type = ACTION_EXCHANGE_FAILED, .exchange = {.number = old}});
    ASSERT_PHASE(EXCHANGE_RUNNING);
    scene.report = (exchange_report_t){.number = old};
    scene_do((action_t){.type = ACTION_EXCHANGE_DONE, .exchange = {.number = old}});
    ASSERT_PHASE(EXCHANGE_RUNNING);
    scene_do((action_t){.type = ACTION_CORRECTION_STARTED, .exchange = {.number = old}});
    TEST_ASSERT_FALSE(scene.effects.correct);
}

// La boîte aux lettres peut contenir un autre rapport que celui annoncé.
static void test_a_report_with_another_number_is_ignored(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene.report = (exchange_report_t){.number = scene.request.number - 1};
    scene_do((action_t){.type = ACTION_EXCHANGE_DONE, .exchange = {.number = scene.request.number}});
    ASSERT_PHASE(EXCHANGE_RUNNING);
    scene.report.number = scene.request.number;
    scene_do((action_t){.type = ACTION_EXCHANGE_DONE, .exchange = {.number = scene.request.number - 1}});
    ASSERT_PHASE(EXCHANGE_RUNNING);
}

static void test_a_silent_exchange_is_abandoned(void)
{
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_wait(EXCHANGE_MAX_MS - 1);
    ASSERT_PHASE(EXCHANGE_RUNNING);
    scene_wait(1);
    TEST_ASSERT_TRUE(scene.effects.abandon_exchange);
    TEST_ASSERT_TRUE(scene.effects.sleep);
    TEST_ASSERT_EQUAL_INT(BLOCKED_UNREACHABLE, app_blocked(&scene.state));
}

static void test_a_silent_server_does_not_accuse_the_plug(void)
{
    scene.state.clock.known = false;
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_TRUE(scene.request.ask_server);
    scene_do_type(ACTION_SERVER_SILENT);
    scene_fail(true);
    TEST_ASSERT_EQUAL_INT(BLOCKED_NO_TIME, app_blocked(&scene.state));
    scene_do_type(ACTION_SERVER_READ); // Par la console.
    TEST_ASSERT_EQUAL_INT(BLOCKED_NOT, app_blocked(&scene.state));
}

static void test_manual_order_starts_at_once_with_the_changes(void)
{
    scene_touch_slot(LONG);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(scene.effects.start_exchange);
    TEST_ASSERT_EQUAL_INT(ORDER_ON, scene.request.order);
    TEST_ASSERT_TRUE(slot_is_active(&scene.request.program, LONG, 0));
    scene_answer();
    TEST_ASSERT_EQUAL_INT(CONFIRMED_ON, scene.state.exchange.confirmation);
    TEST_ASSERT_TRUE(app_plug_is_by_hand(&scene.state));
    scene_wait(CONFIRMATION_MS);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_ON_BY_HAND, scene_view().plug_line);
}

static void test_manual_order_during_an_exchange_starts_right_after(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON);
    TEST_ASSERT_FALSE(scene.effects.start_exchange);
    int number = scene.request.number;
    scene_answer();
    TEST_ASSERT_TRUE(scene.effects.start_exchange);
    TEST_ASSERT_EQUAL_UINT32(number + 1, scene.request.number);
    TEST_ASSERT_EQUAL_INT(ORDER_ON, scene.request.order);
}

static void test_a_failed_manual_order_is_forgotten(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON);
    scene_do((action_t){.type = ACTION_CORRECTION_STARTED, .exchange = {.number = scene.request.number}});
    scene_fail(false);
    TEST_ASSERT_TRUE(scene.state.plug.record.sending); // La prise l'a peut-être reçue : elle sera corrigée.
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_EQUAL_INT(ORDER_NONE, scene.request.order);
}

static void test_an_order_noted_during_a_failed_exchange_is_forgotten(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON);
    scene_fail(false);
    ASSERT_PHASE(EXCHANGE_NONE);
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_EQUAL_INT(ORDER_NONE, scene.request.order);
}

static void test_manual_hour_ends_on_the_screen_without_reading_the_plug(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_TURN_ON);
    scene_answer();
    scene.state.plug.tried_ms += SYNC_PERIOD_MS * 4; // Aucune autre lecture.
    for (int minute = 0; minute < 59; minute++) {
        scene_do_type(ACTION_ELSEWHERE);
        scene_wait(MINUTE_MS);
    }
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_ON_BY_HAND, scene_view().plug_line);
    scene_do_type(ACTION_ELSEWHERE);
    scene_wait(MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_OFF, scene_view().plug_line);
    TEST_ASSERT_FALSE(scene.plug.on);
}

static void test_period_counts_from_the_last_attempt(void)
{
    for (int failed = 0; failed < 2; failed++) {
        scene_init();
        scene_wake(ACTION_WOKEN_BY_WHEEL);
        if (failed) {
            scene_fail(false);
        } else {
            scene_answer();
        }
        int before = scene.exchanges;
        for (int minute = 0; minute < 29; minute++) {
            scene_do_type(ACTION_ELSEWHERE);
            scene_wait(MINUTE_MS);
        }
        TEST_ASSERT_EQUAL_INT(before, scene.exchanges);
        scene_do_type(ACTION_ELSEWHERE);
        scene_wait(MINUTE_MS);
        TEST_ASSERT_EQUAL_INT(before + 1, scene.exchanges);
    }
}

static void test_retry_asks_the_server_and_corrects_only_the_unexplained(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    scene.state.plug.reached = false;
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_TRUE(scene.request.ask_server);
    TEST_ASSERT_FALSE(scene.request.correct_unexplained);
    // Quelqu'un d'autre efface une tâche.
    scene.plug.schedule.count = 1;
    scene.plug.revision++;
    scene_answer();
    ASSERT_PHASE(EXCHANGE_NONE);
    TEST_ASSERT_EQUAL_HEX(PROBLEM_UNEXPLAINED, app_problems(&scene.state));
    TEST_ASSERT_FALSE(app_is_modified(&scene.state)); // L'utilisateur n'a rien changé.
    scene_touch_button(BUTTON_RETRY);
    TEST_ASSERT_TRUE(scene.request.correct_unexplained);
    scene_answer();
    TEST_ASSERT_EQUAL_HEX(0, app_problems(&scene.state));
    TEST_ASSERT_EQUAL_INT(CONFIRMED_SAVED, scene.state.exchange.confirmation);
}

static void test_a_sending_that_does_not_stick_is_a_problem(void)
{
    scene.plug.ignores_sending = true;
    scene_touch_slot(LONG);
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    ASSERT_PHASE(EXCHANGE_NONE);
    TEST_ASSERT_EQUAL_INT(BAND_UNEXPLAINED, scene_view().band);
    TEST_ASSERT_NOT_EQUAL(CENTER_TEXT_SAVED, scene_view().center_text);
}

static void test_confirmation_says_what_was_done(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(CONFIRMED_ANSWER, scene.state.exchange.confirmation);
    const struct {
        int slot, day;
        confirmation_t expected;
    } CASES[] = {{LONG, 0, CONFIRMED_SAVED},
                 {OBJECTIF, 0, CONFIRMED_ON},
                 {OBJECTIF, 0, CONFIRMED_OFF},
                 {LONG, 5, CONFIRMED_ANSWER}};
    for (int i = 0; i < 4; i++) {
        scene_touch_day(CASES[i].day);
        scene_touch_slot(CASES[i].slot);
        scene_wait(SEND_DELAY_MS);
        scene_answer();
        ASSERT_PHASE(EXCHANGE_CONFIRMED);
        TEST_ASSERT_EQUAL_INT(CASES[i].expected, scene.state.exchange.confirmation);
    }
}

// « Modifié » et l'effet immédiat ------------------------------------------------------------------------

static void test_modified_only_for_the_day_in_the_plug(void)
{
    scene_touch_day(5);
    scene_touch_slot(LONG);
    TEST_ASSERT_FALSE(app_is_modified(&scene.state));
    scene_touch_day(0);
    scene_touch_slot(LONG);
    TEST_ASSERT_TRUE(app_is_modified(&scene.state));
    scene_touch_slot(LONG); // Revenu comme avant.
    TEST_ASSERT_FALSE(app_is_modified(&scene.state));
}

static void test_the_end_of_the_day_is_not_a_change(void)
{
    scene.now.utc = sim_paris_ms(2027, 1, 13, 18, 59, 0) / 1000;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    scene_wait(MINUTE_MS + CONFIRMATION_MS); // 19:00 est passé : la prise doit recevoir demain.
    TEST_ASSERT_FALSE(app_is_modified(&scene.state));
}

static void test_adding_a_slot_today_after_sending_tomorrow(void)
{
    scene.now.utc = sim_paris_ms(2027, 1, 13, 20, 0, 0) / 1000;
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(1, app_shown_day(&scene.state));
    slot_set_span(&scene.flash.program, LONG, (span_t){AT(21, 0), AT(22, 0)});
    slot_set_span(&scene.flash.accepted, LONG, (span_t){AT(21, 0), AT(22, 0)});
    wake_and_settle();
    scene_touch_day(0);
    scene_touch_slot(LONG);
    TEST_ASSERT_TRUE(app_is_modified(&scene.state));
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_LOCK);
    TEST_ASSERT_EQUAL_INT(0, app_shown_day(&scene.state)); // La prise est revenue à aujourd'hui.
}

static void test_immediate_effect_is_announced_until_the_next_gesture(void)
{
    scene_touch_slot(OBJECTIF);
    TEST_ASSERT_EQUAL_INT(BAND_TURNS_ON, scene_view().band);
    TEST_ASSERT_EQUAL_INT(BUTTON_UNDO, scene_view().band_button);
    scene_touch_day(2);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    TEST_ASSERT_EQUAL_INT(EFFECT_TURNS_ON, app_immediate_effect(&scene.state)); // Toujours dans la feuille.
    scene_touch_slot(LONG); // Un autre jour : pas de nouvel effet.
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

static void test_undo_in_the_band(void)
{
    scene_touch_slot(OBJECTIF);
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_FALSE(active(OBJECTIF, 0));
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

// Bogue : le cadran cache l'annonce, et l'appui suivant sur le cadran l'effaçait avant qu'on l'ait vue.
static void set_two_hours_in_a_row(void)
{
    scene_touch_slot(LONG); // 15:00–16:00. Il est 12:00.
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    scene_touch_hour(LONG, false);
    scene_turn_dial(AT(11, 0));
    scene_touch_hour(TIGRE, true); // Sans attendre la fermeture. Cette heure-là n'a pas d'effet immédiat.
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    scene_turn_dial(AT(10, 0));
}

static void test_the_dial_does_not_swallow_an_immediate_effect(void)
{
    set_two_hours_in_a_row();
    scene_wait(DIAL_DELAY_MS);
    TEST_ASSERT_EQUAL_INT(BAND_TURNS_ON, scene_view().band);
    // « Annuler » défait l'heure de Tigre : la prise doit encore s'allumer. Puis celle de Long.
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_EQUAL_INT(AT(11, 0), span(TIGRE).end);
    TEST_ASSERT_EQUAL_INT(AT(11, 0), span(LONG).start);
    TEST_ASSERT_EQUAL_INT(BAND_TURNS_ON, scene_view().band);
    TEST_ASSERT_EQUAL_INT(BUTTON_UNDO, scene_view().band_button);
    scene_touch_button(BUTTON_UNDO);
    TEST_ASSERT_EQUAL_INT(AT(15, 0), span(LONG).start);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

static void test_closing_the_dial_by_a_touch_keeps_the_immediate_effect(void)
{
    set_two_hours_in_a_row();
    scene_do_type(ACTION_ELSEWHERE); // Ferme le cadran.
    TEST_ASSERT_EQUAL_INT(BAND_TURNS_ON, scene_view().band);
    scene_do_type(ACTION_ELSEWHERE); // Cette fois, l'annonce était affichée.
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

// La ligne de la prise l'a déjà dit : le bandeau ne le répète pas.
static void test_the_sheet_also_shows_the_immediate_effect(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_day(0);
    scene_do_type(ACTION_WHEEL_DOWN);
    scene_touch_slot(OBJECTIF);
    scene_do_type(ACTION_WHEEL_UP);
    scene_touch_button(BUTTON_UNDO);
    scene_touch_button(BUTTON_REDO);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_TURNS_ON, scene_view().plug_line);
    scene_do_type(ACTION_WHEEL_DOWN);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

static void test_no_immediate_effect_if_a_gesture_already_did_it(void)
{
    scene_press_plug_button();
    wake_and_settle();
    scene_do_type(ACTION_WHEEL_DOWN);
    scene_touch_slot(OBJECTIF);
    TEST_ASSERT_EQUAL_INT(EFFECT_NONE, app_immediate_effect(&scene.state));
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
}

// Alertes ----------------------------------------------------------------------------------------------

static void test_a_gesture_ignores_only_the_visible_problem(void)
{
    scene.plug.schedule.count = 1;
    scene.plug.revision++;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band); // Attend un geste, ou la fin de l'échange du réveil.
    scene_answer();
    TEST_ASSERT_EQUAL_INT(BAND_BATTERY, scene_view().band);
    scene_do_type(ACTION_ELSEWHERE);
    TEST_ASSERT_EQUAL_INT(BAND_UNEXPLAINED, scene_view().band);
    scene_do_type(ACTION_LIFT); // Le même appui.
    TEST_ASSERT_EQUAL_INT(BAND_UNEXPLAINED, scene_view().band);
    scene_do_type(ACTION_ELSEWHERE);
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    // Tout revient au réveil suivant.
    scene_wait(LOCK_DELAY_MS);
    scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_EQUAL_INT(BAND_BATTERY, scene_view().band);
}

static void test_a_problem_found_alone_waits_for_a_gesture(void)
{
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    scene_do_type(ACTION_ELSEWHERE);
    TEST_ASSERT_EQUAL_INT(BAND_BATTERY, scene_view().band);
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_OK}); // Résolu.
    TEST_ASSERT_EQUAL_INT(BAND_NONE, scene_view().band);
    TEST_ASSERT_EQUAL_HEX(0, scene.state.alerts.announced);
}

static void test_battery_alert_does_not_blink(void)
{
    const struct {
        int charge;
        bool low;
    } CASES[] = {{BATTERY_LOW + 1, false}, {BATTERY_LOW, true}, {BATTERY_LOW + 1, true},
                 {BATTERY_OK - 1, true},   {BATTERY_OK, false}, {BATTERY_OK - 1, false}};
    for (int i = 0; i < 6; i++) {
        scene_do((action_t){.type = ACTION_BATTERY, .charge = CASES[i].charge});
        TEST_ASSERT_EQUAL_INT(CASES[i].low, scene.state.battery.low);
    }
}

// Horloge ----------------------------------------------------------------------------------------------

static void test_correcting_the_clock_does_not_change_durations(void)
{
    const int SHIFTS[] = {-3600, 3600, -86400 * 3, 86400 * 3};
    for (int i = 0; i < 4; i++) {
        scene_init();
        wake_and_settle();
        scene_touch_day(4);
        scene_touch_slot(LONG);
        scene_shift_clock(SHIFTS[i]);
        scene_do_type(ACTION_SERVER_READ);
        ASSERT_PHASE(EXCHANGE_WAITING);
        scene_wait(SEND_DELAY_MS - 1);
        ASSERT_PHASE(EXCHANGE_WAITING);
        scene_wait(1);
        ASSERT_PHASE(EXCHANGE_RUNNING);
        TEST_ASSERT_TRUE(scene.state.screen.unlocked);
    }
}

static void test_clock_is_unverified_after_a_day(void)
{
    scene.state.clock.verified_at = scene.now.utc - CLOCK_VERIFIED_DURATION + 30;
    scene_wait(29000);
    TEST_ASSERT_EQUAL_HEX(0, app_problems(&scene.state));
    scene_wait(1000);
    TEST_ASSERT_EQUAL_HEX(PROBLEM_CLOCK, app_problems(&scene.state));
}

// Démarrage et veille ------------------------------------------------------------------------------------

static void test_start_keeps_what_the_locked_screen_shows(void)
{
    scene.plug.schedule.count = 1;
    scene.plug.revision++;
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(CENTER_TEXT_UNEXPLAINED, scene_view().center_text);
    scene_wake(ACTION_WOKEN_BY_CLOCK); // Pendant la lecture, le problème reste affiché.
    TEST_ASSERT_EQUAL_INT(CENTER_TEXT_UNEXPLAINED, scene_view().center_text);
    scene_fail(false);
    TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, scene_view().band);
    int64_t since = scene_view().since;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_EQUAL_INT(BAND_UNREACHABLE, scene_view().band);
    TEST_ASSERT_EQUAL_INT64(since, scene_view().since);
    TEST_ASSERT_FALSE(scene_view().slots_react); // Toujours bloqué pendant l'échange.
}

static void test_start_keeps_the_battery_alert(void)
{
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    app_state_t state = app_state_start(&scene.flash, scene.now, true, BATTERY_OK - 1);
    TEST_ASSERT_TRUE(state.battery.low);
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_OK});
    state = app_state_start(&scene.flash, scene.now, true, BATTERY_OK - 1);
    TEST_ASSERT_FALSE(state.battery.low);
}

static void test_first_start_reads_only_the_server(void)
{
    scene.flash = (app_saved_t){0};
    scene.state = app_state_start(&scene.flash, scene.now, false, 80);
    scene.pending = false;
    scene_do_type(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_TRUE(scene.request.ask_server);
    TEST_ASSERT_FALSE(scene.request.plug);
    TEST_ASSERT_EQUAL_INT(BAND_NO_TIME, scene_view().band);
    scene_answer();
    ASSERT_PHASE(EXCHANGE_NONE);
    TEST_ASSERT_EQUAL_INT(BAND_NO_PLUG, scene_view().band);
    // Les plages d'exemple (PLG-07), une fois l'heure connue.
    TEST_ASSERT_EQUAL_INT(3, scene.state.program.count);
    TEST_ASSERT_TRUE(slot_is_active(&scene.state.program, 0, 0));
    // Sans prise, et l'heure lue depuis peu, il n'y a rien à échanger.
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_TRUE(scene.effects.sleep);
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_FALSE(scene.effects.start_exchange);
    TEST_ASSERT_TRUE(scene.effects.sleep);
}

static void test_a_change_survives_a_restart(void)
{
    scene_touch_slot(LONG);
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_TRUE(app_is_modified(&scene.state));
    TEST_ASSERT_TRUE(scene.request.correct_unexplained);
    scene_answer();
    TEST_ASSERT_FALSE(app_is_modified(&scene.state));
}

static void test_next_wake_up(void)
{
    scene_wait(LOCK_DELAY_MS - CONFIRMATION_MS); // Déjà réveillé depuis 10 secondes.
    TEST_ASSERT_TRUE(scene.effects.sleep);
    // Compté depuis le début du dernier essai : deux synchronisations sont espacées de 30 minutes au plus.
    int since = (scene.now.ms - scene.state.plug.tried_ms) / 1000;
    TEST_ASSERT_EQUAL_INT(30 * 60 - since, scene.effects.sleep_seconds);
    // La nuit du passage à l'heure d'été, réveil à 3:00.
    scene.now.utc = sim_paris_ms(2027, 3, 28, 1, 50, 0) / 1000;
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(10 * 60, scene.effects.sleep_seconds);
    TEST_ASSERT_EQUAL_INT(3 * 3600, local_from_utc(scene.now.utc + scene.effects.sleep_seconds).second);
}

static void test_a_failed_save_is_retried_once(void)
{
    scene_do_type(ACTION_SAVE_FAILED);
    TEST_ASSERT_TRUE(scene.effects.save_failed);
    TEST_ASSERT_FALSE(scene.effects.save);
    scene_wait(LOCK_DELAY_MS);
    TEST_ASSERT_TRUE(scene.effects.sleep && scene.effects.save);
    scene_do_type(ACTION_SAVE_FAILED);
    TEST_ASSERT_TRUE(scene.effects.sleep);
    TEST_ASSERT_FALSE(scene.effects.save);
}

// Modes techniques -------------------------------------------------------------------------------------

static void start_mode(technical_mode_t mode)
{
    scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = mode});
}

static void test_mode_locks_the_screen_and_holds_exchanges(void)
{
    scene_touch_slot(LONG);
    start_mode(MODE_ENTRY);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    TEST_ASSERT_FALSE(scene.effects.start_exchange);
    TEST_ASSERT_TRUE(scene.effects.console_ready);
    scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_FALSE(scene.state.screen.unlocked);
    scene_wait(MODE_DELAY_MS - 1);
    TEST_ASSERT_FALSE(scene.pending || scene.effects.sleep);
    scene_wait(1); // Oublié : il finit seul, et le changement part.
    TEST_ASSERT_TRUE(scene.effects.start_exchange);
    TEST_ASSERT_TRUE(slot_is_active(&scene.request.program, LONG, 0));
}

static void test_mode_waits_for_the_exchange(void)
{
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    start_mode(MODE_ENTRY);
    TEST_ASSERT_FALSE(scene.effects.console_ready);
    scene_answer();
    TEST_ASSERT_TRUE(scene.effects.console_ready);
}

static void test_console_changes_slots(void)
{
    scene_touch_slot(LONG);
    start_mode(MODE_ENTRY);
    slot_request_t request = {.slot = TIGRE, .name = "Lucarne", .span = {AT(6, 0), AT(7, 0)}};
    scene_wait(MODE_DELAY_MS - 1);
    TEST_ASSERT_EQUAL_INT(SLOT_OK, scene_request(ACTION_SLOT_ADDED, request)); // Prolonge le mode.
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_FULL, scene_request(ACTION_SLOT_ADDED, request));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_TAKEN, scene_request(ACTION_SLOT_RENAMED, request));
    strcpy(request.name, "Glacier");
    scene.name_is_wide = true;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_WIDE, scene_request(ACTION_SLOT_RENAMED, request));
    scene.name_is_wide = false;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, scene_request(ACTION_SLOT_RENAMED, request));
    scene.name_is_wide = true; // Ne compte pas pour un retrait.
    TEST_ASSERT_EQUAL_STRING("Glacier", scene.state.program.slots[TIGRE].name);
    TEST_ASSERT_EQUAL_INT(SLOT_OK, scene_request(ACTION_SLOT_REMOVED, request));
    TEST_ASSERT_EQUAL_INT(CHANGE_NONE, history_to_undo(&scene.state.history).kind);
    scene_wait(MODE_DELAY_MS - 1);
    TEST_ASSERT_EQUAL_INT(MODE_ENTRY, scene.state.mode.kind);
    scene_do_type(ACTION_MODE_ENDED);
    TEST_ASSERT_EQUAL_INT(4, scene.request.program.count);
}

static void test_a_new_plug_replaces_the_old_one(void)
{
    start_mode(MODE_PROVISIONING);
    scene_do_type(ACTION_PLUG_PROVISIONED);
    scene.plug = (scene_plug_t){.revision = 3};
    TEST_ASSERT_FALSE(scene.state.plug.record.confirmed);
    scene_do_type(ACTION_MODE_ENDED);
    scene_answer();
    TEST_ASSERT_EQUAL_INT(PLUG_IN_SYNC, plug_result(scene.state.plug.causes));
    TEST_ASSERT_EQUAL_INT(4, scene.plug.schedule.count);
}

static void test_plug_wifi_is_cut_even_after_a_restart(void)
{
    start_mode(MODE_PLUG_WIFI);
    TEST_ASSERT_NOT_EQUAL(0, scene.flash.wifi_until);
    scene_wait(20 * MINUTE_MS);
    start_mode(MODE_PLUG_WIFI); // Ne prolonge pas le WiFi.
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_FALSE(scene.pending);
    scene_wait(10 * MINUTE_MS - 1);
    TEST_ASSERT_FALSE(scene.pending);
    scene_wait(1);
    TEST_ASSERT_TRUE(scene.request.cut_wifi);
    scene_fail(false);
    TEST_ASSERT_NOT_EQUAL(0, scene.flash.wifi_until); // Pas coupé : le prochain échange recommence.
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    TEST_ASSERT_TRUE(scene.request.cut_wifi);
    scene_answer();
    TEST_ASSERT_EQUAL_INT64(0, scene.flash.wifi_until);
}

// Quelqu'un a effacé les tâches de la prise : elle ne s'allumera pas, et l'écran ne doit pas le dire (AFF-03).
static void test_the_screen_follows_the_tasks_read_in_the_plug(void)
{
    scene_wait_until(17, 59);
    scene.plug.schedule.count = 0;
    scene.plug.revision++;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    TEST_ASSERT_EQUAL_HEX(PROBLEM_UNEXPLAINED, app_problems(&scene.state));
    scene_wait(MINUTE_MS + SECOND_MS);
    TEST_ASSERT_FALSE(scene.plug.on);
    TEST_ASSERT_EQUAL_INT(PLUG_LINE_OFF, scene_view().plug_line);
}

static void test_a_correction_that_starts_too_late_is_abandoned(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene.now.ms += EXCHANGE_MAX_MS;
    scene_do((action_t){.type = ACTION_CORRECTION_STARTED, .exchange = {.number = scene.request.number}});
    TEST_ASSERT_TRUE(scene.effects.abandon_exchange);
    TEST_ASSERT_FALSE(scene.effects.correct);
    TEST_ASSERT_FALSE(scene.state.plug.record.sending);
}

static void test_console_is_refused_when_not_ready(void)
{
    program_t before = scene.state.program;
    slot_request_t request = {.slot = LONG};
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_BUSY, scene_request(ACTION_SLOT_REMOVED, request)); // Pas de mode technique.
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    start_mode(MODE_ENTRY);
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_BUSY, scene_request(ACTION_SLOT_REMOVED, request)); // Échange en cours.
    TEST_ASSERT_TRUE(program_equal(&before, &scene.state.program));
    scene_answer();
    TEST_ASSERT_EQUAL_INT(SLOT_OK, scene_request(ACTION_SLOT_REMOVED, request));
}

// Le programme ne se décale qu'une fois l'heure lue, pendant l'échange. Un geste doit y survivre.
static void test_a_lost_clock_does_not_undo_a_gesture(void)
{
    scene_touch_day(1);
    scene_touch_slot(OBJECTIF); // Demain seulement.
    scene_wait(SEND_DELAY_MS);
    scene_answer();
    int64_t lost = 26 * 365 * INT64_C(86400);
    scene_shift_clock(86400 + 60 * 60 - lost); // Le lendemain à 13:00, pendant la plage.
    scene.plug.schedule = schedule_for_day(&scene.state.program, 1);
    scene.plug.on = false;
    scene.plug.source = PLUG_SOURCE_BUTTON;
    scene.clock_lost = lost;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    TEST_ASSERT_EQUAL_INT(BLOCKED_NO_TIME, app_blocked(&scene.state));
    scene_answer();
    TEST_ASSERT_EQUAL_INT(BLOCKED_NOT, app_blocked(&scene.state));
    TEST_ASSERT_FALSE(scene.plug.on);
    TEST_ASSERT_TRUE(app_plug_is_by_hand(&scene.state));
}

static void test_midnight_between_the_reading_and_the_answer(void)
{
    scene.now.utc = sim_paris_ms(2027, 1, 13, 23, 59, 50) / 1000;
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_answer(); // La prise contient demain.
    slot_set_active(&scene.state.program, LONG, 0, true); // Aujourd'hui et demain diffèrent.
    scene.state.plug.accepted = scene.state.program;
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene.report = (exchange_report_t){.number = scene.request.number, .utc = scene.now.utc,
                                .plug = {.schedule = scene.plug.schedule, .revision = scene.plug.revision,
                                         .source = PLUG_SOURCE_TASK, .has_time = true, .time = scene.now.utc}};
    scene.now.utc += 15;
    scene.now.ms += 15 * SECOND_MS;
    scene.pending = false;
    scene_do((action_t){.type = ACTION_EXCHANGE_DONE, .exchange = {.number = scene.request.number}});
    TEST_ASSERT_EQUAL_HEX(0, scene.state.plug.causes);
    TEST_ASSERT_TRUE(program_equal(&scene.state.program, &scene.state.plug.accepted));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_wheel_unlocks_without_opening_the_sheet);
    RUN_TEST(test_screen_locks_two_minutes_after_the_last_gesture);
    RUN_TEST(test_a_finger_left_on_the_screen_does_not_prevent_sleep);
    RUN_TEST(test_lock_button_works_only_in_the_sheet);
    RUN_TEST(test_dial_keeps_the_hour_however_it_closes);
    RUN_TEST(test_dial_waits_for_the_last_drawing);
    RUN_TEST(test_an_hour_shown_after_the_lift_does_not_hold_the_dial_open);
    RUN_TEST(test_the_dial_closes_sooner_after_a_slide);
    RUN_TEST(test_a_long_press_that_sets_nothing_is_a_tap);
    RUN_TEST(test_closing_the_dial_uses_the_touch);
    RUN_TEST(test_dial_moves_both_hours_from_the_initial_ones);
    RUN_TEST(test_dial_stays_open_when_the_plug_becomes_unreachable);
    RUN_TEST(test_sheet_opens_by_itself_only_after_waking_up);
    RUN_TEST(test_sheet_does_not_open_by_itself_with_a_problem);
    RUN_TEST(test_waking_up_during_a_periodic_exchange);
    RUN_TEST(test_two_fast_touches_choose_a_slot_for_the_new_day);
    RUN_TEST(test_touching_a_slot_fixes_the_shown_day);
    RUN_TEST(test_a_chosen_day_keeps_its_date_at_midnight);
    RUN_TEST(test_the_day_changes_with_the_plug);
    RUN_TEST(test_undo_and_redo_show_the_day_of_the_change);
    RUN_TEST(test_undoing_an_hour_shows_a_day_where_the_slot_is_chosen);
    RUN_TEST(test_a_new_change_forgets_what_could_be_redone);
    RUN_TEST(test_SAI_03_changes_are_sent_once_without_confirmation);
    RUN_TEST(test_nothing_is_sent_while_the_dial_is_open);
    RUN_TEST(test_a_change_during_an_exchange_is_sent_next);
    RUN_TEST(test_locking_sends_at_once);
    RUN_TEST(test_old_answers_are_ignored);
    RUN_TEST(test_a_report_with_another_number_is_ignored);
    RUN_TEST(test_a_silent_exchange_is_abandoned);
    RUN_TEST(test_a_silent_server_does_not_accuse_the_plug);
    RUN_TEST(test_manual_order_starts_at_once_with_the_changes);
    RUN_TEST(test_manual_order_during_an_exchange_starts_right_after);
    RUN_TEST(test_a_failed_manual_order_is_forgotten);
    RUN_TEST(test_an_order_noted_during_a_failed_exchange_is_forgotten);
    RUN_TEST(test_manual_hour_ends_on_the_screen_without_reading_the_plug);
    RUN_TEST(test_period_counts_from_the_last_attempt);
    RUN_TEST(test_retry_asks_the_server_and_corrects_only_the_unexplained);
    RUN_TEST(test_a_sending_that_does_not_stick_is_a_problem);
    RUN_TEST(test_confirmation_says_what_was_done);
    RUN_TEST(test_modified_only_for_the_day_in_the_plug);
    RUN_TEST(test_the_end_of_the_day_is_not_a_change);
    RUN_TEST(test_adding_a_slot_today_after_sending_tomorrow);
    RUN_TEST(test_immediate_effect_is_announced_until_the_next_gesture);
    RUN_TEST(test_undo_in_the_band);
    RUN_TEST(test_the_dial_does_not_swallow_an_immediate_effect);
    RUN_TEST(test_closing_the_dial_by_a_touch_keeps_the_immediate_effect);
    RUN_TEST(test_the_sheet_also_shows_the_immediate_effect);
    RUN_TEST(test_no_immediate_effect_if_a_gesture_already_did_it);
    RUN_TEST(test_a_gesture_ignores_only_the_visible_problem);
    RUN_TEST(test_a_problem_found_alone_waits_for_a_gesture);
    RUN_TEST(test_battery_alert_does_not_blink);
    RUN_TEST(test_correcting_the_clock_does_not_change_durations);
    RUN_TEST(test_clock_is_unverified_after_a_day);
    RUN_TEST(test_start_keeps_what_the_locked_screen_shows);
    RUN_TEST(test_start_keeps_the_battery_alert);
    RUN_TEST(test_first_start_reads_only_the_server);
    RUN_TEST(test_a_change_survives_a_restart);
    RUN_TEST(test_next_wake_up);
    RUN_TEST(test_a_failed_save_is_retried_once);
    RUN_TEST(test_mode_locks_the_screen_and_holds_exchanges);
    RUN_TEST(test_mode_waits_for_the_exchange);
    RUN_TEST(test_console_changes_slots);
    RUN_TEST(test_a_new_plug_replaces_the_old_one);
    RUN_TEST(test_plug_wifi_is_cut_even_after_a_restart);
    RUN_TEST(test_the_screen_follows_the_tasks_read_in_the_plug);
    RUN_TEST(test_a_correction_that_starts_too_late_is_abandoned);
    RUN_TEST(test_console_is_refused_when_not_ready);
    RUN_TEST(test_a_lost_clock_does_not_undo_a_gesture);
    RUN_TEST(test_midnight_between_the_reading_and_the_answer);
    return UNITY_END();
}
