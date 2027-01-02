// SPDX-License-Identifier: MPL-2.0
#include "app_state.h"

#include "durations.h"

bool battery_is_low(bool was_low, int charge)
{
    return was_low ? charge < BATTERY_OK : charge <= BATTERY_LOW;
}

app_saved_t app_saved(const app_state_t *state)
{
    return (app_saved_t){
        .program = state->program,
        .accepted = state->plug.accepted,
        .record = state->plug.record,
        .causes = state->plug.causes,
        .provisioned = state->plug.provisioned,
        .address = state->plug.address,
        .settings_lost = state->settings_lost,
        .reached = state->plug.reached,
        .contact_utc = state->plug.contact_utc,
        .wifi_until = state->plug.wifi_until,
        .battery_low = state->battery.low,
        .verified_at = state->clock.verified_at,
        .tried_at = state->clock.tried_at,
    };
}

exchange_request_t app_exchange_request(const app_state_t *state)
{
    const plug_state_t *plug = &state->plug;
    const exchange_state_t *exchange = &state->exchange;
    return (exchange_request_t){
        .number = exchange->number,
        .ask_server = exchange->ask_server,
        .plug = plug->provisioned,
        .address = plug->address,
        .cut_wifi = plug->wifi_until,
        .correct_unexplained = exchange->correct_unexplained,
        .order = exchange->order,
        .program = exchange->program,
        .accepted = plug->accepted,
        .record = plug->record,
        .clock = state->clock,
    };
}

app_state_t app_state_start(const app_saved_t *saved, instant_t now, bool clock_known, int charge)
{
    app_state_t state = {
        .now = now,
        .clock = {.known = clock_known, .verified_at = saved->verified_at, .tried_at = saved->tried_at},
        .chosen_day = DAY_AUTOMATIC,
        .plug = {.provisioned = saved->provisioned,
                 .address = saved->address,
                 .reached = saved->reached,
                 .contact_utc = saved->contact_utc,
                 .tried_ms = now.ms,
                 .causes = saved->causes,
                 .record = saved->record,
                 .accepted = saved->accepted,
                 .wifi_until = saved->wifi_until},
        .battery = {.charge = charge, .low = battery_is_low(saved->battery_low, charge)},
        .settings_lost = saved->settings_lost,
        .program = saved->program.count ? saved->program : program_new(),
    };
    // Le contrôleur a redémarré pendant que le WiFi de la prise était actif : le mode reprend pour le temps qui
    // reste. S'il n'en reste pas, le premier échange coupe ce WiFi.
    int64_t left_ms = clock_known ? (saved->wifi_until - now.utc) * SECOND_MS : 0;
    if (saved->wifi_until && left_ms > 0 && left_ms <= MODE_DELAY_MS) {
        state.mode = (mode_state_t){MODE_PLUG_WIFI, now.ms + left_ms - MODE_DELAY_MS};
    }
    return state;
}
