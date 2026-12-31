// SPDX-License-Identifier: MPL-2.0
#include "derived.h"

#include "local_time.h"
#include "plug_check.h"
#include "schedule.h"

blocked_t app_blocked(const app_state_t *state)
{
    return !state->clock.known        ? BLOCKED_NO_TIME
           : !state->plug.provisioned ? BLOCKED_NO_PLUG
           : !state->plug.reached     ? BLOCKED_UNREACHABLE
                                      : BLOCKED_NOT;
}

unsigned app_problems(const app_state_t *state)
{
    unsigned problems = state->battery.low ? PROBLEM_BATTERY : 0;
    if (plug_result(state->plug.causes) == PLUG_UNEXPLAINED) {
        problems |= PROBLEM_UNEXPLAINED;
    }
    // Un conflit d'heure encore là après l'échange : le serveur n'a pas répondu (HOR-01).
    if (state->clock.known && (!clock_is_verified(&state->clock, state->now.utc) ||
                               state->plug.causes & PLUG_CLOCK_CONFLICT)) {
        problems |= PROBLEM_CLOCK;
    }
    return problems;
}

unsigned app_visible_problem(const app_state_t *state)
{
    if (!state->screen.unlocked || state->control.kind != CONTROL_NONE || app_blocked(state) ||
        (state->alerts.effect && app_immediate_effect(state))) {
        return 0;
    }
    unsigned visible = app_problems(state) & state->alerts.announced & ~state->alerts.ignored;
    return visible & -visible; // Le bit le plus bas est le plus prioritaire.
}

int app_shown_day(const app_state_t *state)
{
    if (state->chosen_day != DAY_AUTOMATIC) {
        return state->chosen_day;
    }
    const plug_record_t *record = &state->plug.record;
    return record->confirmed && record->date == state->program.today + 1 ? 1 : 0;
}

static int local_second(const app_state_t *state)
{
    return local_from_utc(state->now.utc).second;
}

bool app_is_modified(const app_state_t *state)
{
    const program_t *program = &state->program, *accepted = &state->plug.accepted;
    if (!state->clock.known || program_equal(program, accepted)) {
        return false;
    }
    int minute = local_second(state) / 60;
    schedule_t wanted = schedule_for_day(program, day_to_send(program, minute));
    schedule_t known = schedule_for_day(accepted, day_to_send(accepted, minute));
    return !schedule_equal(&wanted, &known);
}

bool app_is_planned_on(const app_state_t *state, const program_t *program)
{
    day_union_t today = day_union(program, 0);
    return state->clock.known && union_is_on(&today, local_second(state));
}

// La sortie change seule depuis le rapport : on rejoue les tâches de la prise et la fin des durées.
// `alone` devient vrai si elle a reçu un ordre depuis.
static bool replay_output(const app_state_t *state, bool *alone)
{
    const plug_state_t *plug = &state->plug;
    int64_t now = state->now.utc;
    bool on = plug->report.on;
    int64_t last = plug->report_utc;
    int64_t off_at = on && plug->report.seconds_left ? last + plug->report.seconds_left : 0;
    *alone = false;
    int32_t today = local_from_utc(now).date;
    // La prise est relue toutes les 30 minutes : hier et aujourd'hui suffisent.
    for (int32_t date = today - 1; date <= today; date++) {
        for (int i = 0; i < plug->report.schedule.count; i++) {
            const schedule_task_t *task = &plug->report.schedule.tasks[i];
            int64_t start = utc_from_local(date, task->minute * 60);
            bool runs = task->days >> day_of_month(date) & 1;
            if (runs && start >= last && start > plug->report_utc && start <= now) {
                last = start;
                on = task->on;
                off_at = on ? start + task->duration * 60 : 0;
                *alone = true;
            }
        }
    }
    if (on && off_at && off_at <= now) {
        *alone = true;
        return false;
    }
    return on;
}

bool app_plug_is_on(const app_state_t *state)
{
    bool alone;
    return state->plug.has_report ? replay_output(state, &alone)
                                  : app_is_planned_on(state, &state->plug.accepted);
}

bool app_plug_is_by_hand(const app_state_t *state)
{
    const plug_state_t *plug = &state->plug;
    if (!plug->has_report) {
        return false;
    }
    bool alone;
    bool on = replay_output(state, &alone);
    if (alone || on == app_is_planned_on(state, &state->program)) {
        return false;
    }
    // Une coupure de courant efface la trace d'une extinction à la main dans la prise, pas dans le contrôleur.
    return plug_is_by_hand(&plug->record, plug->report.source) ||
           (plug->report.source == PLUG_SOURCE_INIT && !on && state->now.utc < plug->record.off_until);
}

plug_effect_t app_immediate_effect(const app_state_t *state)
{
    bool planned = app_is_planned_on(state, &state->program);
    if (app_blocked(state) || planned == app_is_planned_on(state, &state->plug.accepted) ||
        planned == app_plug_is_on(state)) {
        return EFFECT_NONE;
    }
    return planned ? EFFECT_TURNS_ON : EFFECT_TURNS_OFF;
}
