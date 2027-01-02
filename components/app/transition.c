// SPDX-License-Identifier: MPL-2.0
#include "transition.h"

#include "derived.h"
#include "durations.h"
#include "local_time.h"
#include "plug_check.h"

// Ce que les premières étapes apprennent aux suivantes.
typedef struct {
    app_state_t *state;
    const action_t *action;
    const transition_input_t *input;
    effects_t *effects;
    // Avant l'action.
    unsigned visible_problem;
    bool dial_was_open; // Il cachait les alertes.
    bool planned_on;
    // Étape 1.
    bool done;           // L'échange en cours est fini,
    bool failed;         // ou a échoué.
    bool done_at_wake_up; // C'était celui du réveil,
    bool done_by_gesture; // ou un geste l'avait demandé.
    bool mode_ended;
    // Étape 2.
    bool woken;   // Réveillé par l'utilisateur.
    bool gesture; // Toucher ou molette, sauf le geste qui réveille et le doigt levé.
    bool used;    // Le toucher n'a fait que fermer le cadran.
    // Étapes 3 et 4.
    bool program_changed;
} step_t;

static bool is_touch(action_type_t type)
{
    return type <= ACTION_ELSEWHERE;
}

static bool is_wheel(action_type_t type)
{
    return type == ACTION_WHEEL_UP || type == ACTION_WHEEL_DOWN;
}

static bool is_button(const step_t *step, button_t button)
{
    return step->gesture && !step->used && step->action->type == ACTION_BUTTON && step->action->button == button;
}

static bool is_order(const step_t *step)
{
    return is_button(step, BUTTON_TURN_ON) || is_button(step, BUTTON_TURN_OFF) ||
           is_button(step, BUTTON_TURN_BACK_ON);
}

static bool slot_exists(const app_state_t *state, int slot)
{
    return slot >= 0 && slot < state->program.count;
}

// La console attend un mode technique et la fin de l'échange. Sinon, elle reçoit un refus.
static bool console_is_ready(const app_state_t *state)
{
    return state->mode.kind && state->exchange.phase != EXCHANGE_RUNNING;
}

static void program_changed(step_t *step)
{
    step->program_changed = true;
    step->effects->save = true;
}

// 1. Noter ce que dit l'action ---------------------------------------------------------------------

static void note_time(step_t *step)
{
    app_state_t *state = step->state;
    instant_t now = step->input->now;
    state->now = now;
    if (step->action->type == ACTION_SERVER_READ || step->action->type == ACTION_SERVER_SILENT) {
        clock_record_reading(&state->clock, step->action->type == ACTION_SERVER_READ, now.utc);
        step->effects->save = true;
    }
    if (!state->clock.known) {
        return;
    }
    int32_t before = state->program.today, date = local_from_utc(now.utc).date;
    program_set_today(&state->program, date);
    program_set_today(&state->plug.accepted, date);
    int32_t passed = state->program.today - before;
    if (!passed) {
        return;
    }
    // Le jour choisi garde sa date : demain devient aujourd'hui.
    if (state->chosen_day > 0) {
        int64_t day = (int64_t)state->chosen_day - passed;
        state->chosen_day = day < 0 ? 0 : day >= DAY_COUNT ? DAY_AUTOMATIC : (int)day;
    }
    history_clear(&state->history);
    step->effects->save = true;
}

static void exchange_done(step_t *step, const exchange_report_t *report)
{
    app_state_t *state = step->state;
    plug_state_t *plug = &state->plug;
    step->done = true;
    if (!plug->provisioned) {
        return; // L'échange n'a lu que le serveur de temps.
    }
    if (report->sent) {
        // Le même décalage que dans l'échange, qui a pu apprendre ou corriger la date après l'avoir reçu.
        program_t sent = state->exchange.program;
        program_set_today(&sent, report->sent_today);
        plug_record_sent(&plug->record, &sent, report->sent_day, report->plug.revision);
    }
    if (report->time_set) {
        plug->record.time_set_at = report->utc;
    }
    plug->record.sending = false;
    if (report->output != OUTPUT_UNTOUCHED) {
        plug->record.manual_order = report->output == OUTPUT_MANUAL;
    }
    // Minuit a pu passer pendant l'échange, avant la lecture ou après : le rapport se juge avec le jour de sa lecture.
    program_t program = state->exchange.program;
    program_set_today(&program, local_from_utc(report->utc).date);
    plug->causes = plug_check(&program, &plug->record, report->utc, &report->plug);
    plug_record_gesture(&plug->record, &program, report->utc, &report->plug);
    program_set_today(&program, state->program.today);
    plug->accepted = program;
    plug->reached = true;
    plug->contact_utc = state->now.utc;
    plug->has_report = true;
    plug->report_utc = report->utc;
    plug->report = report->plug;
    if (state->mode.kind != MODE_PLUG_WIFI) {
        plug->wifi_until = 0; // L'échange l'a coupé.
    }
    state->exchange.confirmation = report->switched || report->output == OUTPUT_MANUAL
                                       ? report->plug.on ? CONFIRMED_ON : CONFIRMED_OFF
                                   : report->sent ? CONFIRMED_SAVED
                                                  : CONFIRMED_ANSWER;
    step->effects->save = true;
}

static void exchange_failed(step_t *step, bool server)
{
    app_state_t *state = step->state;
    step->failed = true;
    state->plug.order = ORDER_NONE; // Elle ne doit pas partir une demi-heure après.
    if (!server) {
        state->plug.reached = false;
        step->effects->save = true;
    }
}

static void note_exchange(step_t *step)
{
    app_state_t *state = step->state;
    const action_t *action = step->action;
    exchange_state_t *exchange = &state->exchange;
    if (exchange->phase != EXCHANGE_RUNNING) {
        return;
    }
    // La réponse d'un ancien échange est ignorée.
    const exchange_report_t *report = step->input->report;
    step->effects->exchange = exchange->number;
    if (action->type == ACTION_EXCHANGE_DONE && action->exchange.number == exchange->number &&
        report->number == exchange->number) {
        exchange_done(step, report);
    } else if (action->type == ACTION_EXCHANGE_FAILED && action->exchange.number == exchange->number) {
        exchange_failed(step, action->exchange.server);
    } else if (state->now.ms >= exchange->until_ms) {
        step->effects->abandon_exchange = true;
        exchange_failed(step, !state->plug.provisioned || !state->clock.known);
    } else if (action->type == ACTION_CORRECTION_STARTED && action->exchange.number == exchange->number) {
        exchange->correcting = true;
        state->plug.record.sending = true;
        step->effects->save = step->effects->correct = true;
    }
    step->done_at_wake_up = step->done && exchange->at_wake_up;
    step->done_by_gesture = step->done && exchange->by_gesture;
}

static void note_mode(step_t *step)
{
    app_state_t *state = step->state;
    mode_state_t *mode = &state->mode;
    const action_t *action = step->action;
    int64_t now = state->now.ms;
    bool command = action->type == ACTION_SLOT_ADDED || action->type == ACTION_SLOT_RENAMED ||
                   action->type == ACTION_SLOT_REMOVED || action->type == ACTION_PLUG_PROVISIONED ||
                   (action->type == ACTION_MODE_STARTED && action->mode == mode->kind);
    if (mode->kind && (action->type == ACTION_MODE_ENDED ||
                       (now - mode->command_ms >= MODE_DELAY_MS && (!command || mode->kind == MODE_PLUG_WIFI)))) {
        mode->kind = MODE_NONE;
        step->mode_ended = true;
    } else if (mode->kind && command && mode->kind != MODE_PLUG_WIFI) {
        mode->command_ms = now;
    } else if (!mode->kind && action->type == ACTION_MODE_STARTED &&
               (action->mode != MODE_PLUG_WIFI || state->plug.provisioned)) {
        *mode = (mode_state_t){action->mode, now};
        if (action->mode == MODE_PLUG_WIFI) {
            // Enregistré pour couper ce WiFi même après un redémarrage (SEC-01).
            state->plug.wifi_until = state->now.utc + MODE_DELAY_MS / SECOND_MS;
            step->effects->save = true;
        }
    }
}

static void plug_provisioned(step_t *step)
{
    // L'ancienne prise est oubliée (SRV-02). La nouvelle n'a encore rien reçu.
    plug_state_t *plug = &step->state->plug;
    *plug = (plug_state_t){
        .provisioned = true,
        .address = step->action->plug,
        .reached = true,
        .contact_utc = step->state->now.utc,
        .tried_ms = plug->tried_ms,
        .accepted = {.today = step->state->program.today},
    };
    step->state->settings_lost = false;
    step->effects->save = true;
}

static void note(step_t *step)
{
    app_state_t *state = step->state;
    const action_t *action = step->action;
    note_time(step);
    step->planned_on = app_is_planned_on(state, &state->program);
    note_exchange(step);
    note_mode(step);
    if (action->type == ACTION_BATTERY) {
        bool low = battery_is_low(state->battery.low, action->charge);
        step->effects->save |= low != state->battery.low;
        state->battery = (battery_state_t){action->charge, low};
    } else if (action->type == ACTION_SAVE_FAILED) {
        state->save_failed = true;
        step->effects->save_failed = true;
    } else if (action->type == ACTION_PLUG_PROVISIONED && console_is_ready(state)) {
        plug_provisioned(step);
    }
}

// 2. Écran -----------------------------------------------------------------------------------------

static void update_screen(step_t *step)
{
    app_state_t *state = step->state;
    screen_state_t *screen = &state->screen;
    const action_t *action = step->action;
    bool wheel = is_wheel(action->type), touch = is_touch(action->type);
    if (!screen->unlocked) {
        if ((wheel || action->type == ACTION_WOKEN_BY_WHEEL) && !state->mode.kind) {
            *screen = (screen_state_t){.unlocked = true, .gesture_ms = state->now.ms};
            state->save_retried = false;
            step->woken = true;
        }
        return;
    }
    if (touch || wheel || action->type == ACTION_LIFT) {
        screen->gesture_ms = state->now.ms;
        step->gesture = action->type != ACTION_LIFT;
    }
    if (touch || action->type == ACTION_LIFT) {
        screen->finger = touch;
    }
    if ((state->control.kind == CONTROL_SHEET && is_button(step, BUTTON_LOCK)) || state->mode.kind ||
        state->now.ms - screen->gesture_ms >= LOCK_DELAY_MS) {
        *screen = (screen_state_t){0};
    }
}

// 3. Contrôle ouvert -------------------------------------------------------------------------------

static void close_dial(step_t *step)
{
    app_state_t *state = step->state;
    control_state_t dial = state->control;
    state->control = (control_state_t){0};
    if (dial.span.start == dial.initial.start && dial.span.end == dial.initial.end) {
        return;
    }
    slot_set_span(&state->program, dial.slot, dial.span);
    history_add(&state->history, (change_t){.kind = CHANGE_SPAN,
                                            .slot = dial.slot,
                                            .before = dial.initial,
                                            .after = dial.span});
    program_changed(step);
}

// Ouvre le cadran sur l'heure touchée.
static void open_dial(step_t *step)
{
    app_state_t *state = step->state;
    int slot = step->action->slot, day = app_shown_day(state);
    if (app_blocked(state) || !slot_exists(state, slot)) {
        return;
    }
    span_t span = state->program.slots[slot].span;
    state->control = (control_state_t){.kind = CONTROL_DIAL,
                                       .slot = slot,
                                       .end = step->action->end,
                                       .initial = span,
                                       .span = span,
                                       .opening = true,
                                       .until_ms = state->now.ms + DIAL_DELAY_MS};
    state->chosen_day = day;
}

static void turn_dial(control_state_t *dial, int minute)
{
    if (minute < 0 || minute > DAY_END) {
        return;
    }
    minute -= minute % SLOT_STEP;
    dial->span = dial->end ? span_with_end(dial->initial, minute) : span_with_start(dial->initial, minute);
}

static void update_dial(step_t *step)
{
    app_state_t *state = step->state;
    control_state_t *dial = &state->control;
    action_type_t type = step->action->type;
    if (type == ACTION_DIAL_SHOWN) {
        turn_dial(dial, step->action->minute);
        dial->slid |= dial->opening;
    } else if (type == ACTION_DIAL || type == ACTION_LIFT || type == ACTION_SCREEN_DRAWN) {
        dial->opening &= type == ACTION_SCREEN_DRAWN;
        dial->slid &= type != ACTION_DIAL;
        // « Dessin terminé » : le délai laisse le temps de voir l'image.
        dial->until_ms = state->now.ms + (dial->slid ? DIAL_SLIDE_DELAY_MS : DIAL_DELAY_MS);
    } else if (is_touch(type)) {
        step->used = true;
        close_dial(step);
        if (type == ACTION_HOUR) {
            open_dial(step);
        }
    } else if (!state->screen.finger && state->now.ms >= dial->until_ms) {
        close_dial(step);
    }
}

static void update_control(step_t *step)
{
    app_state_t *state = step->state;
    control_kind_t kind = state->control.kind;
    action_type_t type = step->action->type;
    if (!state->screen.unlocked) {
        if (kind == CONTROL_DIAL) {
            close_dial(step);
        }
        state->control = (control_state_t){0};
        return;
    }
    if (step->done_at_wake_up && kind != CONTROL_SHEET && !app_blocked(state) && !app_problems(state) &&
        state->plug.causes & PLUG_GESTURE && app_plug_is_by_hand(state)) {
        if (kind == CONTROL_DIAL) {
            close_dial(step);
        }
        state->control = (control_state_t){.kind = CONTROL_SHEET};
    } else if (kind == CONTROL_DIAL) {
        update_dial(step);
    } else if (!step->gesture) {
        return;
    } else if (kind == CONTROL_NONE && type == ACTION_HOUR) {
        open_dial(step);
    } else if (kind == CONTROL_NONE && type == ACTION_WHEEL_UP) {
        state->control.kind = CONTROL_SHEET;
    } else if (kind == CONTROL_SHEET && type == ACTION_WHEEL_DOWN) {
        state->control.kind = CONTROL_NONE;
    }
}

// 4. Programme et jour choisi ----------------------------------------------------------------------

static void toggle_slot(step_t *step)
{
    app_state_t *state = step->state;
    int slot = step->action->slot, day = app_shown_day(state);
    if (!slot_exists(state, slot)) {
        return;
    }
    bool active = !slot_is_active(&state->program, slot, day);
    slot_set_active(&state->program, slot, day, active);
    history_add(&state->history, (change_t){.kind = CHANGE_ACTIVE, .slot = slot, .day = day, .active = active});
    state->chosen_day = day;
    program_changed(step);
}

// Montre le jour d'une action annulée ou rétablie (SAI-12).
static void show_change(app_state_t *state, change_t change)
{
    int shown = app_shown_day(state);
    if (change.kind == CHANGE_ACTIVE) {
        shown = change.day;
    } else if (!slot_is_active(&state->program, change.slot, shown)) {
        for (int day = DAY_COUNT - 1; day >= 0; day--) {
            shown = slot_is_active(&state->program, change.slot, day) ? day : shown;
        }
    }
    state->chosen_day = shown;
}

static void undo_or_redo(step_t *step, bool undo)
{
    app_state_t *state = step->state;
    uint32_t number = step->action->change;
    change_t change = undo ? history_undo(&state->history, number, &state->program)
                           : history_redo(&state->history, number, &state->program);
    if (change.kind) {
        show_change(state, change);
        program_changed(step);
    }
}

static void apply_request(step_t *step)
{
    program_t *program = &step->state->program;
    const slot_request_t *request = step->input->request;
    step->effects->reply = true;
    if (!console_is_ready(step->state)) {
        step->effects->result = SLOT_REFUSED_BUSY;
        return;
    }
    if (step->action->type != ACTION_SLOT_REMOVED && !step->input->name_fits) {
        step->effects->result = SLOT_REFUSED_WIDE;
        return;
    }
    slot_result_t result = step->action->type == ACTION_SLOT_ADDED ? slot_add(program, request->name, request->span)
                           : step->action->type == ACTION_SLOT_RENAMED
                               ? slot_rename(program, request->slot, request->name)
                               : slot_remove(program, request->slot);
    step->effects->result = result;
    if (result == SLOT_OK) {
        history_clear(&step->state->history);
        program_changed(step);
    }
}

static void update_program(step_t *step)
{
    app_state_t *state = step->state;
    const action_t *action = step->action;
    if (action->type == ACTION_SLOT_ADDED || action->type == ACTION_SLOT_RENAMED ||
        action->type == ACTION_SLOT_REMOVED) {
        apply_request(step);
    }
    if (!state->screen.unlocked) {
        history_clear(&state->history);
        state->chosen_day = DAY_AUTOMATIC;
        return;
    }
    if (!step->gesture || step->used || app_blocked(state)) {
        return;
    }
    bool sheet = state->control.kind == CONTROL_SHEET, closed = state->control.kind == CONTROL_NONE;
    if (action->type == ACTION_SLOT && closed) {
        toggle_slot(step);
    } else if (action->type == ACTION_DAY && action->day >= 0 && action->day < DAY_COUNT) {
        state->chosen_day = action->day;
    } else if (is_button(step, BUTTON_UNDO) && (sheet || state->alerts.effect)) {
        undo_or_redo(step, true);
    } else if (is_button(step, BUTTON_REDO) && sheet) {
        undo_or_redo(step, false);
    }
}

// 5. Échange avec la prise -------------------------------------------------------------------------

static void start_exchange(step_t *step, bool by_gesture, bool retry)
{
    app_state_t *state = step->state;
    plug_state_t *plug = &state->plug;
    exchange_state_t *exchange = &state->exchange;
    bool ask_server = retry || clock_reading_is_due(&state->clock, state->now.utc);
    plug->tried_ms = state->now.ms;
    if (!plug->provisioned && !ask_server) {
        exchange->phase = EXCHANGE_NONE;
        return; // Aucune prise, et rien à demander au serveur.
    }
    *exchange = (exchange_state_t){
        .phase = EXCHANGE_RUNNING,
        .number = exchange->number + 1,
        .until_ms = state->now.ms + EXCHANGE_MAX_MS,
        .at_wake_up = step->woken,
        .by_gesture = by_gesture,
        .ask_server = ask_server,
        .correct_unexplained =
            app_is_modified(state) || (retry && plug_result(plug->causes) == PLUG_UNEXPLAINED),
        .order = plug->order,
        .program = state->program,
    };
    step->effects->start_exchange = true;
    plug->order = ORDER_NONE;
}

static void wait_before_sending(app_state_t *state)
{
    state->exchange.phase = EXCHANGE_WAITING;
    state->exchange.until_ms = state->now.ms + SEND_DELAY_MS;
}

static void finish_exchange(step_t *step)
{
    app_state_t *state = step->state;
    exchange_state_t *exchange = &state->exchange;
    exchange->phase = EXCHANGE_NONE;
    if (step->failed || app_blocked(state) || state->plug.order) {
        return; // Une commande notée relance un échange aussitôt.
    }
    if (!program_equal(&state->program, &state->plug.accepted)) {
        wait_before_sending(state);
    } else if (state->screen.unlocked && plug_result(state->plug.causes) != PLUG_UNEXPLAINED) {
        exchange->phase = EXCHANGE_CONFIRMED;
        exchange->until_ms = state->now.ms + CONFIRMATION_MS;
    }
}

static void update_exchange(step_t *step)
{
    app_state_t *state = step->state;
    exchange_state_t *exchange = &state->exchange;
    bool dial = state->control.kind == CONTROL_DIAL, unlocked = state->screen.unlocked;
    if (is_order(step) && state->control.kind == CONTROL_SHEET && !app_blocked(state)) {
        order_t order = is_button(step, BUTTON_TURN_OFF) ? ORDER_OFF : ORDER_ON;
        // Un second appui, avant que l'écran ait retiré le bouton, ne demande rien de plus que l'échange en cours.
        bool running = exchange->phase == EXCHANGE_RUNNING && exchange->order == order;
        state->plug.order = running ? ORDER_NONE : order;
    }
    if (step->done || step->failed) {
        finish_exchange(step);
    } else if (step->program_changed && exchange->phase != EXCHANGE_RUNNING && !app_blocked(state)) {
        if (program_equal(&state->program, &state->plug.accepted)) {
            exchange->phase = EXCHANGE_NONE; // Tout est revenu comme avant : rien à envoyer.
        } else {
            wait_before_sending(state);
        }
    }
    if (exchange->phase == EXCHANGE_RUNNING) {
        exchange->at_wake_up |= step->woken;
        exchange->by_gesture |= step->woken;
        return;
    }
    bool over = state->now.ms >= exchange->until_ms;
    if (exchange->phase == EXCHANGE_CONFIRMED && (over || dial || !unlocked)) {
        exchange->phase = EXCHANGE_NONE;
    }
    if (state->mode.kind) {
        state->plug.order = ORDER_NONE; // Une commande manuelle part tout de suite, ou jamais.
        return; // La fin du mode lancera un échange.
    }
    bool retry = is_button(step, BUTTON_RETRY);
    if (step->woken || retry || state->plug.order) {
        start_exchange(step, true, retry);
    } else if (step->action->type == ACTION_WOKEN_BY_CLOCK || step->mode_ended) {
        start_exchange(step, false, false);
    } else if (exchange->phase == EXCHANGE_WAITING && (over || !unlocked) && !dial) {
        start_exchange(step, true, false);
    } else if (exchange->phase == EXCHANGE_NONE && state->now.ms - state->plug.tried_ms >= SYNC_PERIOD_MS && !dial) {
        start_exchange(step, false, false);
    }
}

// 6. Alertes ---------------------------------------------------------------------------------------

static void update_alerts(step_t *step)
{
    app_state_t *state = step->state;
    alert_state_t *alerts = &state->alerts;
    unsigned problems = app_problems(state);
    if (step->woken) {
        *alerts = (alert_state_t){.announced = problems};
    }
    if (step->gesture && !is_button(step, BUTTON_RETRY)) {
        alerts->ignored |= step->visible_problem;
        alerts->announced |= problems;
        // On ne ferme que ce qui était affiché. Après « Annuler », l'effet reste annoncé s'il aura encore lieu.
        alerts->effect &= step->dial_was_open || is_button(step, BUTTON_UNDO);
    }
    if (step->program_changed && app_is_planned_on(state, &state->program) != step->planned_on) {
        alerts->effect = app_immediate_effect(state) != EFFECT_NONE;
    }
    if (step->done_by_gesture) {
        alerts->announced |= problems;
    }
    // Un problème résolu s'oublie, comme un effet qui a eu lieu.
    alerts->announced &= problems;
    alerts->ignored &= problems;
    alerts->effect &= state->screen.unlocked && app_immediate_effect(state) != EFFECT_NONE;
}

// Veille -------------------------------------------------------------------------------------------

static int seconds_to_wake_up(const app_state_t *state)
{
    int64_t left = (state->plug.tried_ms + SYNC_PERIOD_MS - state->now.ms) / SECOND_MS;
    if (state->clock.known) {
        // Après le passage à l'heure d'été, la prise doit être remise à l'heure (HOR-02).
        int64_t summer = summer_time_start(state->now.utc, state->now.utc + left);
        left = summer ? summer - state->now.utc : left;
    }
    return left > 1 ? left : 1;
}

static void update_sleep(step_t *step)
{
    app_state_t *state = step->state;
    effects_t *effects = step->effects;
    effects->console_ready = console_is_ready(state);
    effects->sleep = !state->screen.unlocked && state->exchange.phase == EXCHANGE_NONE && !state->mode.kind;
    if (!effects->sleep) {
        return;
    }
    effects->sleep_seconds = seconds_to_wake_up(state);
    if (state->save_failed && !state->save_retried) {
        effects->save = true;
        state->save_retried = true;
    }
    state->save_failed = false;
}

void transition(app_state_t *state, const action_t *action, const transition_input_t *input, effects_t *effects)
{
    *effects = (effects_t){0};
    step_t step = {
        .state = state,
        .action = action,
        .input = input,
        .effects = effects,
        .visible_problem = app_visible_problem(state),
        .dial_was_open = state->control.kind == CONTROL_DIAL,
    };
    note(&step);
    update_screen(&step);
    update_control(&step);
    update_program(&step);
    update_exchange(&step);
    update_alerts(&step);
    update_sleep(&step);
}
