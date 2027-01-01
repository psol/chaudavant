// SPDX-License-Identifier: MPL-2.0
#include "view.h"

#include "derived.h"
#include "local_time.h"

typedef struct {
    center_t center;
    center_text_t text;
} center_view_t;

static center_view_t locked_center(const app_state_t *state, blocked_t blocked, unsigned problems)
{
    if (state->exchange.phase == EXCHANGE_RUNNING && state->exchange.correcting) {
        return (center_view_t){CENTER_PLUG_WAITING, CENTER_TEXT_SYNCING};
    }
    if (problems & PROBLEM_BATTERY) {
        return (center_view_t){CENTER_PROBLEM, CENTER_TEXT_BATTERY};
    }
    if (blocked) {
        return (center_view_t){CENTER_PROBLEM, CENTER_TEXT_NONE};
    }
    if (problems) {
        return (center_view_t){CENTER_PROBLEM, problems & PROBLEM_UNEXPLAINED ? CENTER_TEXT_UNEXPLAINED
                                                                              : CENTER_TEXT_UNVERIFIED};
    }
    return (center_view_t){CENTER_LOGO, CENTER_TEXT_NONE};
}

static center_view_t unlocked_center(const app_state_t *state, blocked_t blocked, unsigned problems)
{
    static const center_text_t CONFIRMATIONS[] = {
        [CONFIRMED_ANSWER] = CENTER_TEXT_ANSWERS,
        [CONFIRMED_SAVED] = CENTER_TEXT_SAVED,
        [CONFIRMED_ON] = CENTER_TEXT_PLUG_ON,
        [CONFIRMED_OFF] = CENTER_TEXT_PLUG_OFF,
    };
    if (state->control.kind == CONTROL_DIAL) {
        return (center_view_t){CENTER_NOTHING, CENTER_TEXT_NONE};
    }
    if (state->exchange.phase == EXCHANGE_RUNNING) {
        return (center_view_t){CENTER_PLUG_WAITING, CENTER_TEXT_SYNCING};
    }
    if (blocked) {
        return (center_view_t){CENTER_PROBLEM, problems & PROBLEM_BATTERY ? CENTER_TEXT_BATTERY : CENTER_TEXT_NONE};
    }
    if (app_is_modified(state)) {
        return (center_view_t){CENTER_PLUG_WAITING, CENTER_TEXT_MODIFIED};
    }
    if (state->exchange.phase == EXCHANGE_CONFIRMED) {
        return (center_view_t){CENTER_PLUG_CHECKED, CONFIRMATIONS[state->exchange.confirmation]};
    }
    return (center_view_t){problems & PROBLEM_CLOCK ? CENTER_HOUR_UNVERIFIED : CENTER_HOUR, CENTER_TEXT_NONE};
}

static band_t band(const app_state_t *state, blocked_t blocked)
{
    if (state->control.kind != CONTROL_NONE) {
        return BAND_NONE; // La feuille le remplace, et le cadran ne doit pas être interrompu.
    }
    if (blocked) {
        return blocked == BLOCKED_NO_TIME ? BAND_NO_TIME : blocked == BLOCKED_NO_PLUG ? BAND_NO_PLUG : BAND_UNREACHABLE;
    }
    if (state->alerts.effect) {
        plug_effect_t effect = app_immediate_effect(state);
        if (effect) {
            return effect == EFFECT_TURNS_ON ? BAND_TURNS_ON : BAND_TURNS_OFF;
        }
    }
    unsigned visible = app_visible_problem(state);
    return visible == PROBLEM_BATTERY       ? BAND_BATTERY
           : visible == PROBLEM_UNEXPLAINED ? BAND_UNEXPLAINED
           : visible == PROBLEM_CLOCK       ? BAND_UNVERIFIED
                                            : BAND_NONE;
}

static button_t band_button(const app_state_t *state, band_t band, bool can_undo)
{
    if (!state->screen.unlocked) {
        return BUTTON_NONE;
    }
    if (band == BAND_TURNS_ON || band == BAND_TURNS_OFF) {
        return can_undo ? BUTTON_UNDO : BUTTON_NONE; // Minuit a pu vider l'historique.
    }
    bool retry = band == BAND_NO_TIME || band == BAND_UNREACHABLE || band == BAND_UNEXPLAINED ||
                 band == BAND_UNVERIFIED;
    return retry && state->exchange.phase != EXCHANGE_RUNNING ? BUTTON_RETRY : BUTTON_NONE;
}

static plug_line_t plug_line(const app_state_t *state, blocked_t blocked)
{
    if (state->exchange.phase == EXCHANGE_RUNNING) {
        return PLUG_LINE_SYNCING;
    }
    if (blocked) {
        return blocked == BLOCKED_NO_TIME   ? PLUG_LINE_NO_TIME
               : blocked == BLOCKED_NO_PLUG ? PLUG_LINE_NO_PLUG
                                            : PLUG_LINE_UNREACHABLE;
    }
    plug_effect_t effect = app_immediate_effect(state);
    if (effect) {
        return effect == EFFECT_TURNS_ON ? PLUG_LINE_TURNS_ON : PLUG_LINE_TURNS_OFF;
    }
    bool by_hand = app_plug_is_by_hand(state);
    return app_plug_is_on(state) ? by_hand ? PLUG_LINE_ON_BY_HAND : PLUG_LINE_ON
           : by_hand             ? PLUG_LINE_OFF_BY_HAND
                                 : PLUG_LINE_OFF;
}

static button_t plug_button(plug_line_t line)
{
    static const button_t BUTTONS[] = {
        [PLUG_LINE_NO_TIME] = BUTTON_RETRY,           [PLUG_LINE_UNREACHABLE] = BUTTON_RETRY,
        [PLUG_LINE_ON] = BUTTON_TURN_OFF,             [PLUG_LINE_ON_BY_HAND] = BUTTON_TURN_OFF,
        [PLUG_LINE_OFF_BY_HAND] = BUTTON_TURN_BACK_ON, [PLUG_LINE_OFF] = BUTTON_TURN_ON,
    };
    return BUTTONS[line];
}

view_t app_view(const app_state_t *state)
{
    blocked_t blocked = app_blocked(state);
    unsigned problems = app_problems(state);
    bool unlocked = state->screen.unlocked;
    center_view_t center = unlocked ? unlocked_center(state, blocked, problems)
                                    : locked_center(state, blocked, problems);
    view_t view = {
        .unlocked = unlocked,
        .center = center.center,
        .center_text = center.text,
        .band = band(state, blocked),
        .slots_react = unlocked && !blocked,
        .shown_day = app_shown_day(state),
        .program = state->program,
        .control = state->control.kind,
        .undo = history_to_undo(&state->history),
        .redo = history_to_redo(&state->history),
        .plug_line = plug_line(state, blocked),
        .charge = state->battery.charge,
        .battery_low = state->battery.low,
    };
    view.plug_button = plug_button(view.plug_line);
    view.can_undo = view.undo.kind && !blocked;
    view.can_redo = view.redo.kind && !blocked;
    view.band_button = band_button(state, view.band, view.can_undo);
    if (view.band == BAND_UNREACHABLE) {
        view.since = state->plug.contact_utc;
    } else if (view.band == BAND_UNVERIFIED || view.center_text == CENTER_TEXT_UNVERIFIED) {
        view.since = state->clock.verified_at;
    }
    if (state->clock.known) {
        view.minute = local_from_utc(state->now.utc).second / 60;
    }
    slot_order(&state->program, view.order);
    if (state->control.kind == CONTROL_DIAL) {
        view.dial_slot = state->control.slot;
        view.dial_end = state->control.end;
        view.program.slots[state->control.slot].span = state->control.span;
    }
    return view;
}

static bool change_equal(const change_t *a, const change_t *b)
{
    return a->kind == b->kind && a->slot == b->slot && a->day == b->day && a->active == b->active &&
           a->before.start == b->before.start && a->before.end == b->before.end && a->after.start == b->after.start &&
           a->after.end == b->after.end;
}

bool view_equal_except_minute(const view_t *a, const view_t *b)
{
    for (int i = 0; i < a->program.count; i++) {
        if (a->order[i] != b->order[i]) {
            return false;
        }
    }
    return a->unlocked == b->unlocked && a->center == b->center && a->center_text == b->center_text &&
           a->band == b->band && a->band_button == b->band_button && a->since == b->since &&
           a->slots_react == b->slots_react && a->shown_day == b->shown_day && a->program.today == b->program.today &&
           program_equal(&a->program, &b->program) && a->control == b->control && a->dial_slot == b->dial_slot &&
           a->dial_end == b->dial_end && change_equal(&a->undo, &b->undo) && change_equal(&a->redo, &b->redo) &&
           a->can_undo == b->can_undo && a->can_redo == b->can_redo && a->plug_line == b->plug_line &&
           a->plug_button == b->plug_button && a->charge == b->charge && a->battery_low == b->battery_low;
}

bool view_equal(const view_t *a, const view_t *b)
{
    bool shows_hour = a->center == CENTER_HOUR || a->center == CENTER_HOUR_UNVERIFIED;
    return view_equal_except_minute(a, b) && (!shows_hour || a->minute == b->minute);
}
