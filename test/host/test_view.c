// SPDX-License-Identifier: MPL-2.0
// La vue : chaque ligne des tableaux de priorité de specs/screen_design.md. Une ligne passe avant toutes celles qui
// la suivent : on part de la moins prioritaire, et on ajoute les autres situations une à une.
#include "app_scene.h"
#include "plug_check.h"
#include "unity.h"

static app_state_t *const state = &scene.state;

void setUp(void)
{
    scene_init();
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    scene_wait(CONFIRMATION_MS);
}

void tearDown(void)
{
}

static void unverify(void)
{
    state->clock.verified_at = scene.now.utc - CLOCK_VERIFIED_DURATION;
}

static void assert_center(center_t center, center_text_t text)
{
    view_t view = scene_view();
    TEST_ASSERT_EQUAL_INT(center, view.center);
    TEST_ASSERT_EQUAL_INT(text, view.center_text);
}

static void assert_band(band_t band, button_t button)
{
    view_t view = scene_view();
    TEST_ASSERT_EQUAL_INT(band, view.band);
    TEST_ASSERT_EQUAL_INT(button, view.band_button);
}

static void assert_line(plug_line_t line, button_t button)
{
    view_t view = scene_view();
    TEST_ASSERT_EQUAL_INT(line, view.plug_line);
    TEST_ASSERT_EQUAL_INT(button, view.plug_button);
}

static void test_center_unlocked(void)
{
    assert_center(CENTER_HOUR, CENTER_TEXT_NONE);
    TEST_ASSERT_EQUAL_INT(AT(12, 0), scene_view().minute);
    unverify();
    assert_center(CENTER_HOUR_UNVERIFIED, CENTER_TEXT_NONE);
    state->battery.low = true; // Non bloquant : l'heure reste.
    state->plug.causes = PLUG_STATE_UNKNOWN;
    assert_center(CENTER_HOUR_UNVERIFIED, CENTER_TEXT_NONE);
    state->exchange.phase = EXCHANGE_CONFIRMED;
    const center_text_t TEXTS[] = {CENTER_TEXT_ANSWERS, CENTER_TEXT_SAVED, CENTER_TEXT_PLUG_ON, CENTER_TEXT_PLUG_OFF};
    for (confirmation_t done = CONFIRMED_ANSWER; done <= CONFIRMED_OFF; done++) {
        state->exchange.confirmation = done;
        assert_center(CENTER_PLUG_CHECKED, TEXTS[done]);
    }
    slot_set_active(&state->program, LONG, 0, true);
    assert_center(CENTER_PLUG_WAITING, CENTER_TEXT_MODIFIED);
    state->plug.reached = false;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_BATTERY);
    state->battery.low = false;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_NONE);
    state->exchange.phase = EXCHANGE_RUNNING;
    assert_center(CENTER_PLUG_SYNCING, CENTER_TEXT_SYNCING);
    state->control.kind = CONTROL_DIAL;
    assert_center(CENTER_NOTHING, CENTER_TEXT_NONE);
}

static void test_center_locked(void)
{
    scene_wait(LOCK_DELAY_MS - CONFIRMATION_MS);
    assert_center(CENTER_LOGO, CENTER_TEXT_NONE);
    state->plug.report.on = true;
    assert_center(CENTER_LOGO, CENTER_TEXT_NONE);
    unverify();
    assert_center(CENTER_PROBLEM, CENTER_TEXT_UNVERIFIED);
    TEST_ASSERT_EQUAL_INT64(state->clock.verified_at, scene_view().since);
    state->plug.causes = PLUG_SCHEDULE_CHANGED;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_UNEXPLAINED);
    state->battery.low = true;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_BATTERY);
    assert_band(BAND_NONE, BUTTON_NONE);
    state->plug.reached = false;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_BATTERY);
    assert_band(BAND_UNREACHABLE, BUTTON_NONE);
    state->battery.low = false;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_NONE);
    // Réveillé seul, une simple lecture ne se voit pas.
    state->exchange.phase = EXCHANGE_RUNNING;
    assert_center(CENTER_PROBLEM, CENTER_TEXT_NONE);
    state->exchange.correcting = true;
    assert_center(CENTER_PLUG_SYNCING, CENTER_TEXT_SYNCING);
    TEST_ASSERT_FALSE(scene_view().slots_react);
}

static void test_band(void)
{
    assert_band(BAND_NONE, BUTTON_NONE);
    unverify();
    state->alerts.announced = PROBLEM_CLOCK | PROBLEM_UNEXPLAINED | PROBLEM_BATTERY;
    assert_band(BAND_UNVERIFIED, BUTTON_RETRY);
    TEST_ASSERT_EQUAL_INT64(state->clock.verified_at, scene_view().since);
    state->plug.causes = PLUG_STATE_UNKNOWN;
    assert_band(BAND_UNEXPLAINED, BUTTON_RETRY);
    state->battery.low = true;
    assert_band(BAND_BATTERY, BUTTON_NONE);
    state->alerts.ignored = PROBLEM_BATTERY;
    assert_band(BAND_UNEXPLAINED, BUTTON_RETRY);
    state->exchange.phase = EXCHANGE_RUNNING;
    assert_band(BAND_UNEXPLAINED, BUTTON_NONE);
    state->alerts.effect = true;
    slot_set_active(&state->program, OBJECTIF, 0, true);
    history_add(&state->history, (change_t){.kind = CHANGE_ACTIVE, .slot = OBJECTIF, .active = true});
    assert_band(BAND_TURNS_ON, BUTTON_UNDO);
    state->plug.accepted = state->program;
    state->plug.report.on = true;
    slot_set_active(&state->program, OBJECTIF, 0, false);
    assert_band(BAND_TURNS_OFF, BUTTON_UNDO);
    history_clear(&state->history); // À minuit : plus rien à annuler.
    assert_band(BAND_TURNS_OFF, BUTTON_NONE);
    state->exchange.phase = EXCHANGE_NONE;
    state->plug.reached = false;
    assert_band(BAND_UNREACHABLE, BUTTON_RETRY);
    TEST_ASSERT_EQUAL_INT64(state->plug.contact_utc, scene_view().since);
    TEST_ASSERT_FALSE(scene_view().slots_react);
    state->plug.provisioned = false;
    assert_band(BAND_NO_PLUG, BUTTON_NONE);
    state->settings_lost = true;
    assert_band(BAND_LOST, BUTTON_NONE);
    state->clock.known = false;
    assert_band(BAND_NO_TIME, BUTTON_RETRY);
    // La feuille et le cadran le cachent.
    state->control.kind = CONTROL_SHEET;
    assert_band(BAND_NONE, BUTTON_NONE);
    state->control.kind = CONTROL_DIAL;
    assert_band(BAND_NONE, BUTTON_NONE);
}

static void test_plug_line(void)
{
    assert_line(PLUG_LINE_OFF, BUTTON_TURN_ON);
    state->plug.report.on = true; // Origine : une tâche. Contraire, mais pas à la main.
    assert_line(PLUG_LINE_ON, BUTTON_TURN_OFF);
    state->plug.report.source = PLUG_SOURCE_BUTTON;
    assert_line(PLUG_LINE_ON_BY_HAND, BUTTON_TURN_OFF);
    slot_set_active(&state->program, OBJECTIF, 0, true);
    assert_line(PLUG_LINE_ON, BUTTON_TURN_OFF); // La prise est déjà dans l'état demandé.
    state->plug.accepted = state->program;
    state->plug.report.on = false;
    assert_line(PLUG_LINE_OFF_BY_HAND, BUTTON_TURN_BACK_ON);
    state->plug.report.source = PLUG_SOURCE_INIT; // Une coupure de courant a effacé la trace du geste.
    state->plug.record.off_until = scene.now.utc + 60;
    assert_line(PLUG_LINE_OFF_BY_HAND, BUTTON_TURN_BACK_ON);
    state->plug.report.on = true;
    slot_set_active(&state->program, OBJECTIF, 0, false);
    assert_line(PLUG_LINE_TURNS_OFF, BUTTON_NONE);
    state->plug.report.on = false;
    state->plug.accepted = state->program;
    slot_set_active(&state->program, OBJECTIF, 0, true);
    assert_line(PLUG_LINE_TURNS_ON, BUTTON_NONE);
    state->plug.reached = false;
    assert_line(PLUG_LINE_UNREACHABLE, BUTTON_RETRY);
    state->plug.provisioned = false;
    assert_line(PLUG_LINE_NO_PLUG, BUTTON_NONE);
    state->settings_lost = true;
    assert_line(PLUG_LINE_NO_PLUG, BUTTON_NONE);
    state->settings_lost = false;
    state->clock.known = false;
    assert_line(PLUG_LINE_NO_TIME, BUTTON_RETRY);
    state->exchange.phase = EXCHANGE_RUNNING;
    assert_line(PLUG_LINE_SYNCING, BUTTON_NONE);
}

// Entre deux lectures, la prise suit sa programmation.
static void test_plug_line_follows_the_schedule(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    scene.now.utc += 5 * 3600 + 59 * 60;
    state->plug.report_utc = scene.now.utc;
    scene_do_type(ACTION_TIME);
    assert_line(PLUG_LINE_OFF, BUTTON_TURN_ON);
    scene.now.utc += 60;
    scene_do_type(ACTION_TIME); // 18:00 environ
    scene.now.utc += 60;
    scene_do_type(ACTION_TIME);
    assert_line(PLUG_LINE_ON, BUTTON_TURN_OFF);
    scene.now.utc += 3600;
    scene_do_type(ACTION_TIME);
    assert_line(PLUG_LINE_OFF, BUTTON_TURN_ON);
}

// Décidé avec le mainteneur : pendant un réglage, seul le cadran change.
static void test_the_screen_waits_for_the_end_of_the_dial(void)
{
    scene_touch_hour(MUSIQUE, false);
    view_t before = scene_view();
    TEST_ASSERT_EQUAL_INT(CONTROL_DIAL, before.control);
    scene_turn_dial(AT(8, 0));
    view_t view = scene_view();
    TEST_ASSERT_TRUE(view_equal(&before, &view));
    TEST_ASSERT_EQUAL_INT(TIGRE, view.order[0]);
    scene_wait(DIAL_DELAY_MS);
    TEST_ASSERT_EQUAL_INT(AT(8, 0), scene_view().program.slots[MUSIQUE].span.start);
    TEST_ASSERT_EQUAL_INT(MUSIQUE, scene_view().order[0]);
}

static void test_sheet_shows_what_can_be_undone(void)
{
    scene_do_type(ACTION_WHEEL_UP);
    TEST_ASSERT_FALSE(scene_view().can_undo || scene_view().can_redo);
    scene_do_type(ACTION_WHEEL_DOWN);
    scene_touch_day(1);
    scene_touch_slot(TIGRE);
    scene_do_type(ACTION_WHEEL_UP);
    view_t view = scene_view();
    TEST_ASSERT_TRUE(view.can_undo);
    TEST_ASSERT_EQUAL_INT(CHANGE_ACTIVE, view.undo.kind);
    TEST_ASSERT_EQUAL_INT(1, view.undo.day);
    TEST_ASSERT_FALSE(view.undo.active);
    state->plug.reached = false; // Bloqué : le texte reste, le bouton est grisé.
    TEST_ASSERT_FALSE(scene_view().can_undo);
    state->plug.reached = true;
    scene_touch_button(BUTTON_UNDO);
    view = scene_view();
    TEST_ASSERT_TRUE(view.can_redo);
    TEST_ASSERT_FALSE(view.can_undo);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_center_unlocked);
    RUN_TEST(test_center_locked);
    RUN_TEST(test_band);
    RUN_TEST(test_plug_line);
    RUN_TEST(test_plug_line_follows_the_schedule);
    RUN_TEST(test_the_screen_waits_for_the_end_of_the_dial);
    RUN_TEST(test_sheet_shows_what_can_be_undone);
    return UNITY_END();
}
