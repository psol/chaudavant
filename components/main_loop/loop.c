// SPDX-License-Identifier: MPL-2.0
#include "loop.h"

#include "action_queue.h"
#include "deadline.h"
#include "inbox.h"
#include "transition.h"

void loop_init(loop_t *loop, const main_loop_functions_t *functions, uint8_t *bits)
{
    *loop = (loop_t){.functions = functions, .page = {SCREEN_WIDTH, SCREEN_HEIGHT, bits}};
}

static void note(loop_t *loop, journal_event_t event)
{
    if (loop->own_count < OWN_EVENTS_MAX) {
        event.utc = loop->functions->now().utc;
        loop->own_events[loop->own_count++] = event;
    }
}

static void run_effects(loop_t *loop, const effects_t *effects)
{
    const main_loop_functions_t *functions = loop->functions;
    if (effects->save_failed) {
        note(loop, (journal_event_t){.kind = JOURNAL_ERROR, .error = "enregistrement en flash raté"});
    }
    if (effects->correct) {
        functions->correct(effects->exchange);
    }
    if (effects->abandon_exchange) {
        functions->abandon_exchange(effects->exchange);
    }
    if (effects->start_exchange) {
        exchange_request_t request = app_exchange_request(&loop->state);
        functions->start_exchange(&request);
    }
    inbox_set_entry(effects->console_ready ? loop->state.mode.kind : MODE_NONE, &loop->state);
    if (effects->reply) {
        inbox_answer_slot_request(effects->result);
    }
    // Il attend la fin du dessin.
    loop->sleep = effects->sleep;
    loop->sleep_seconds = effects->sleep_seconds;
}

static bool changes_slots(action_type_t type)
{
    return type == ACTION_SLOT_ADDED || type == ACTION_SLOT_RENAMED || type == ACTION_SLOT_REMOVED;
}

// Traite une action jusqu'au bout, qu'elle vienne d'une autre tâche ou de la boucle.
static void apply(loop_t *loop, action_t action)
{
    exchange_report_t report = {0};
    if (action.type == ACTION_EXCHANGE_DONE && !inbox_read_report(&report)) {
        return;
    }
    slot_request_t request = {0};
    if (changes_slots(action.type) && !inbox_read_slot_request(&request)) {
        return;
    }
    bool save_failed;
    do {
        transition_input_t input = {.now = loop->functions->now(),
                                    .report = &report,
                                    .request = &request,
                                    .name_fits = screen_name_fits(request.name)};
        effects_t effects;
        transition(&loop->state, &action, &input, &effects);
        save_failed = false;
        if (effects.save) { // Avant les autres effets.
            app_saved_t saved = app_saved(&loop->state);
            save_failed = !loop->functions->save(&saved);
        }
        run_effects(loop, &effects);
        // La transition ne redemande l'enregistrement qu'une fois.
        action = (action_t){.type = ACTION_SAVE_FAILED};
    } while (save_failed);
}

void loop_start(loop_t *loop, const main_loop_start_t *start)
{
    app_saved_t saved = start->saved;
    saved.settings_lost |= start->saved_is_unreadable;
    loop->state = app_state_start(&saved, loop->functions->now(), start->clock_known, start->charge);
    if (start->saved_is_unreadable) {
        note(loop, (journal_event_t){.kind = JOURNAL_ERROR, .error = "état enregistré en flash illisible"});
    }
    if (start->cause == ACTION_WOKEN_BY_CLOCK) {
        note(loop, (journal_event_t){.kind = JOURNAL_WAKE_UP});
    }
    apply(loop, (action_t){.type = start->cause});
}

static bool dial_is_open(const loop_t *loop)
{
    return loop->state.control.kind == CONTROL_DIAL;
}

// L'heure que règle le cadran, selon l'état. Une fin à 24:00 s'y montre à 0 h.
static int dial_minute(const loop_t *loop)
{
    const control_state_t *control = &loop->state.control;
    return control->end ? control->span.end % DAY_END : control->span.start;
}

static void touch(loop_t *loop, finger_t finger)
{
    // Un point déposé avant « dessin terminé » se lit sur l'écran précédent, celui que l'utilisateur voyait.
    action_t action = screen_action_at(&loop->displayed, finger.x, finger.y);
    if (action.type == ACTION_DIAL && dial_is_open(loop)) {
        dial_press(&loop->dial, finger);
    }
    apply(loop, action);
    if (action.type == ACTION_HOUR && dial_is_open(loop)) { // Ouvert, ou rouvert sur une autre heure.
        const control_state_t *control = &loop->state.control;
        dial_open(&loop->dial, &loop->state.program.slots[control->slot], control->end, dial_minute(loop), finger);
    }
}

static void handle(loop_t *loop, action_t action)
{
    finger_t finger = {action.point.x, action.point.y, action.point.ms};
    switch (action.type) {
    case ACTION_TOUCH:
        touch(loop, finger);
        return;
    case ACTION_MOVE:
        if (dial_is_open(loop)) {
            dial_move(&loop->dial, finger);
        }
        return;
    case ACTION_LIFT:
        dial_lift(&loop->dial);
        break;
    case ACTION_SCREEN_DRAWN:
        loop->drawing = false;
        loop->displayed = loop->coming;
        dial_seen(&loop->dial);
        break;
    default:
        break;
    }
    apply(loop, action);
}

static void show(loop_t *loop, show_t what)
{
    loop->drawing = true; // Avant de lancer le dessin : sa fin pourrait arriver tout de suite.
    loop->functions->show(&loop->page, what);
}

static void draw_screen(loop_t *loop, const view_t *view)
{
    screen_draw(view, &loop->page, &loop->coming);
    loop->drawn = *view;
    loop->has_drawn = true;
}

// Ouvert, le cadran se dessine seul : le reste de l'écran attend sa fermeture.
static void draw_dial(loop_t *loop)
{
    dial_t *dial = &loop->dial;
    int aimed = dial_aimed(dial);
    if (dial->drawn == MINUTE_NONE) {
        view_t view = app_view(&loop->state);
        draw_screen(loop, &view);
        targets_add_sector(&loop->coming, dial->center, dial_area(), (action_t){.type = ACTION_DIAL});
    } else if (aimed != dial->drawn) {
        // Retenue dès que son dessin commence : c'est celle que l'utilisateur verra (SAI-02).
        apply(loop, (action_t){.type = ACTION_DIAL_SHOWN, .minute = aimed});
    }
    if (dial_draw(dial, &loop->page, dial_minute(loop))) {
        show(loop, SHOW_DIAL);
    }
}

static void draw(loop_t *loop)
{
    if (loop->drawing) {
        return;
    }
    if (dial_is_open(loop)) {
        draw_dial(loop);
        return;
    }
    view_t view = app_view(&loop->state);
    if (loop->has_drawn && view_equal(&view, &loop->drawn)) {
        return;
    }
    bool only_minute = loop->has_drawn && view_equal_except_minute(&view, &loop->drawn);
    draw_screen(loop, &view);
    show(loop, only_minute ? SHOW_MINUTE : SHOW_SCREEN);
}

static void write_event(loop_t *loop, const journal_event_t *event)
{
    journal_event_t complete = *event;
    complete.battery = loop->state.battery.charge;
    complete.temperature = JOURNAL_TEMPERATURE_UNKNOWN;
    loop->functions->write_journal(&complete);
}

// La carte microSD et l'écran partagent un bus : rien ne s'écrit pendant un dessin.
static void write_journal(loop_t *loop)
{
    if (loop->drawing) {
        return;
    }
    for (int i = 0; i < loop->own_count; i++) {
        write_event(loop, &loop->own_events[i]);
    }
    loop->own_count = 0;
    while (inbox_take_note(&loop->note)) {
        write_event(loop, journal_note_event(&loop->note));
    }
}

void loop_turn(loop_t *loop)
{
    action_t actions[ACTION_QUEUE_SIZE];
    size_t count = inbox_take(actions, ACTION_QUEUE_SIZE);
    for (size_t i = 0; i < count; i++) {
        handle(loop, actions[i]);
    }
    // La boucle ne dépose rien dans la file, qu'elle est seule à vider : pleine, elle s'attendrait elle-même.
    if (loop->functions->now().ms >= app_next_deadline(&loop->state)) {
        apply(loop, (action_t){.type = ACTION_TIME});
    }
    draw(loop);
    write_journal(loop);
    if (loop->sleep && !loop->drawing && !inbox_is_ready()) {
        loop->sleep = false;
        loop->functions->sleep(loop->sleep_seconds);
    }
}

int64_t loop_wait_ms(const loop_t *loop)
{
    int64_t wait = app_next_deadline(&loop->state) - loop->functions->now().ms;
    return wait > 0 ? wait : 0;
}
