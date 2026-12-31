// SPDX-License-Identifier: MPL-2.0
#include "deadline.h"

#include "durations.h"

static void at(int64_t *next, int64_t ms)
{
    if (ms < *next) {
        *next = ms;
    }
}

static int64_t after(const app_state_t *state, int64_t utc)
{
    return state->now.ms + (utc - state->now.utc) * SECOND_MS;
}

int64_t app_next_deadline(const app_state_t *state)
{
    const exchange_state_t *exchange = &state->exchange;
    bool dial = state->control.kind == CONTROL_DIAL;
    // Chaque minute : l'heure affichée, la date, l'état prévu de la prise. Tout cela change à la minute ronde.
    int64_t next = state->now.ms + (60 - state->now.utc % 60) * SECOND_MS;
    if (state->clock.known && state->now.utc < state->clock.verified_at + CLOCK_VERIFIED_DURATION) {
        at(&next, after(state, state->clock.verified_at + CLOCK_VERIFIED_DURATION));
    }
    int64_t off_at = state->plug.report_utc + state->plug.report.seconds_left;
    if (state->now.utc < off_at) {
        at(&next, after(state, off_at)); // La prise s'éteint seule.
    }
    if (state->screen.unlocked) {
        at(&next, state->screen.gesture_ms + LOCK_DELAY_MS);
    }
    if (dial && !state->screen.finger) {
        at(&next, state->control.until_ms);
    }
    if (exchange->phase == EXCHANGE_RUNNING || exchange->phase == EXCHANGE_CONFIRMED ||
        (exchange->phase == EXCHANGE_WAITING && !dial && !state->mode.kind)) {
        at(&next, exchange->until_ms);
    }
    if (exchange->phase == EXCHANGE_NONE && !dial && !state->mode.kind) {
        at(&next, state->plug.tried_ms + SYNC_PERIOD_MS);
    }
    if (state->mode.kind) {
        at(&next, state->mode.command_ms + MODE_DELAY_MS);
    }
    return next;
}
