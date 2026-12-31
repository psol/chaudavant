// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #8 : essayer l'écran en anneau, sans prise. Un appui sur la molette ouvre
// les réglages. Voir README.md.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "action_queue.h"
#include "driver/gpio.h"
#include "epd.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gesture.h"
#include "paint.h"
#include "plan.h"
#include "touch.h"
#include "view.h"

// Réglages.
#define CLEAN_DELAY_US 600000     // Repos avant d'effacer les traces.
#define SENDING_US 4000000        // Durée simulée d'un envoi à la prise.
#define TRYING_US 3000000         // Durée simulée d'une action.
#define FAILED_TRIES 1            // « Réessayer » échoue d'abord, pour voir les deux résultats.
#define CONFIRM_US 10000000      // Durée de la confirmation (AFF-17).
#define SLEEP_US 120000000        // Sans action, repos simulé : jour prévu (AFF-11) et logo (AFF-05).
#define DIAL_OPEN_US 2000000      // Le cadran reste ouvert après le dernier dessin.
#define DIAL_PAUSE_MS 100         // Temps passé sur une heure pour la choisir.
#define DIAL_MARGIN 20            // On peut toucher un peu hors du cadran.
#define POLL_MS 15
#define UNDO_COUNT 20
#define PIN_WHEEL_UP GPIO_NUM_37
#define PIN_WHEEL_PRESS GPIO_NUM_38
#define PIN_WHEEL_DOWN GPIO_NUM_39

static const gesture_settings_t curve_settings = {
    .step_minutes = 5, .segment_px = 16, .neutral_px = 50, .turn_minutes = 60, .speed_counts = true,
};

static const span_t first_slots[][MAX_SLOTS] = {
    // Courtes et séparées de 45 minutes, puis longues.
    {{7 * 60, 7 * 60 + 45}, {8 * 60 + 30, 9 * 60 + 15}, {10 * 60, 15 * 60}, {12 * 60, 14 * 60},
     {17 * 60, 18 * 60}, {19 * 60 + 30, 21 * 60}},
    // Deux chevauchements, au même endroit du cadran le matin et le soir.
    {{8 * 60, 9 * 60 + 30}, {9 * 60, 10 * 60 + 30}, {20 * 60, 21 * 60 + 30}, {21 * 60, 23 * 60},
     {13 * 60, 14 * 60}, {16 * 60, 17 * 60 + 30}},
};

static view_t view = {
    .trial = {.control = CONTROL_DIAL, .choice = CHOICE_AROUND, .slot_count = 4, .delay_s = 10, .today = 1,
              .clock = 20 * 60 + 30, .plug = PLUG_ANSWERS, .time_checked = 1, .battery = 82,
              .keeps_flick = 1},
};
static const struct {
    int *value;
    int choices[4], count;
    bool restarts;  // Changer ce réglage remet les choix de départ.
} options[OPTION_COUNT] = {
    {&view.trial.choice, {CHOICE_AROUND, CHOICE_BELOW, CHOICE_WORDS}, 3, false},
    {&view.trial.slot_count, {3, 4, 5, 6}, 4, true},
    {&view.trial.control, {CONTROL_DIAL, CONTROL_CURVE}, 2, false},
    {&view.trial.slot_set, {0, 1}, 2, true},
    {&view.trial.delay_s, {0, 5, 10, 20}, 4, false},
    {&view.trial.today, {0, 1}, 2, true},
    {&view.trial.clock, {20 * 60 + 30, 7 * 60 + 30, 8 * 60, 10 * 60}, 4, true},
    {&view.trial.plug, {PLUG_ANSWERS, PLUG_UNREACHABLE, PLUG_SWITCHED}, 3, false},
    {&view.trial.time_checked, {0, 1}, 2, false},
    {&view.trial.battery, {82, LOW_BATTERY}, 2, false},
    {&view.trial.paced, {0, 1}, 2, false},
    {&view.trial.keeps_flick, {1, 0}, 2, false},
};

// Pile d'annulation. Avant `done`, chaque entrée garde le plan d'avant l'action ; après, celui à rétablir.
static struct {
    plan_t plan;
    int day, slot;  // `day` vaut -1 pour une heure, qui change tous les jours.
    char text[64];
} history[UNDO_COUNT];
static int history_count, history_done;
static bool failed;          // L'écran ne répond plus.
static bool needs_clean;
static int64_t touched_us;   // Dernière action de l'utilisateur.
static int64_t confirm_us;
static int64_t trying_us;    // Début de l'action en cours.
static int failed_tries;

// Mesures, pour savoir si une lenteur vient du tactile ou du dessin.
static struct {
    int64_t compose_us, last_us;
    int composes, samples, longest_gap_ms;
} stats;
static int64_t sync_us;      // Début de la temporisation ou de l'envoi.

// Écran ----------------------------------------------------------------------------------

static bool screen_is_idle(void)
{
    uint16_t engines = 1;
    failed = failed || !epd_active(&engines);
    return !failed && !engines;
}

static void flush(void)
{
    failed = failed || !paint_flush();
}

static void compose(void)
{
    int64_t start = esp_timer_get_time();
    view_compose(&view);
    stats.compose_us += esp_timer_get_time() - start;
    stats.composes++;
}

static void log_stats(void)
{
    printf("STATS %d samples, longest gap %d ms, %d drawings of %d us\n", stats.samples, stats.longest_gap_ms,
           stats.composes, stats.composes ? (int)(stats.compose_us / stats.composes) : 0);
}

static void redraw(void)
{
    compose();
    failed = failed || !epd_wait_idle();
    flush();
    needs_clean = true;
}

static void redraw_all(void)
{
    compose();
    failed = failed || !epd_wait_idle() || !paint_clean_all();
    needs_clean = false;
}

// Plages et prise ------------------------------------------------------------------------

// Vrai si l'état prévu en ce moment n'est plus celui que la prise exécute (SAI-11).
static bool output_changes(void)
{
    return view_planned_on(&view, &view.plan) != view_planned_on(&view, &view.applied);
}

// Une situation à la fois, la plus importante d'abord.
static notice_t find_notice(void)
{
    if (view.trial.plug == PLUG_UNREACHABLE) {
        return NOTICE_PLUG;
    }
    if (view.trial.battery <= LOW_BATTERY) {
        return NOTICE_BATTERY;
    }
    return view.trial.time_checked ? NOTICE_NONE : NOTICE_TIME;
}

// Au réveil, une prise allumée ou éteinte à la main ouvre la feuille (AFF-15), même si le jour affiché est un
// autre. Un problème s'affiche dans le bandeau.
static void wake(void)
{
    view.notice = find_notice();
    view.sheet_code = false;
    view.sheet_open = view.trial.plug != PLUG_UNREACHABLE &&
                      view.plug_on != view_planned_on(&view, &view.applied);
}

static void refresh_history(void)
{
    snprintf(view.undo_text, sizeof(view.undo_text), "%s",
             history_done ? history[history_done - 1].text : "");
    snprintf(view.redo_text, sizeof(view.redo_text), "%s",
             history_done < history_count ? history[history_done].text : "");
}

static void clear_history(void)
{
    history_count = history_done = 0;
    refresh_history();
}

static void simulate_plug(void)
{
    view.plug_on = view_planned_on(&view, &view.applied) != (view.trial.plug == PLUG_SWITCHED);
}

static void restart_trial(void)
{
    plan_t plan = {.count = view.trial.slot_count, .today_frozen = !view.trial.today};
    const span_t *slots = first_slots[view.trial.slot_set];
    memcpy(plan.slots, slots, sizeof(first_slots[0]));
    memcpy(plan.today, slots, sizeof(first_slots[0]));
    plan.active[0] = plan.active[3] = 1 << 0;
    plan.active[1] = 1 << 0 | 1 << 1;
    plan.active[6] = 1 << 2;
    view.plan = view.applied = plan;
    clear_history();
    view.slot = 0;
    view.day = plan_shown_day(&plan, view.trial.clock);
    view.confirm = CONFIRM_NONE;
    view.message[0] = 0;
    view.sync = view.trial.plug == PLUG_UNREACHABLE ? SYNC_FAILED : SYNC_DONE;
    view.trying = TRY_NONE;
    simulate_plug();
    wake();
}

// Vrai si la prise contient déjà ce que les choix demandent.
static bool plug_is_current(void)
{
    int now = view.trial.clock;
    schedule_t wanted = plan_union(&view.plan, plan_plug_day(&view.plan, now));
    schedule_t held = plan_union(&view.applied, plan_plug_day(&view.applied, now));
    return schedule_equal(&wanted, &held);
}

// Tout changement attend la fin de la temporisation (SAI-03). S'il ne touche pas la journée contenue
// dans la prise, il n'y a rien à envoyer : on la relit seulement (AFF-17).
static void start_sync(void)
{
    view.confirm = CONFIRM_NONE;
    if (view.sync == SYNC_FAILED) {
        return;
    }
    sync_us = esp_timer_get_time();
    view.only_reads = plug_is_current() && !output_changes();
    if (view.only_reads) {
        view.applied = view.plan;
    }
    view.sync = view.trial.delay_s ? SYNC_WAITING : SYNC_SENDING;
}

// Le bandeau n'annonce que ce qui allume ou éteint la prise tout de suite. Le reste se voit à l'écran.
static void replace_plan(const plan_t *plan)
{
    bool before = view_planned_on(&view, &view.plan), after = view_planned_on(&view, plan);
    view.plan = *plan;
    view.message[0] = 0;
    if (after != before && after != view.plug_on) {
        snprintf(view.message, sizeof(view.message), "La prise va s'%s", after ? "allumer" : "éteindre");
        printf("ANNOUNCED %s\n", after ? "on" : "off");
    }
    start_sync();
}

// Un nouveau changement efface ce qui pouvait être rétabli.
static void change_plan(const plan_t *plan, int day, int slot, const char *text)
{
    if (history_done == UNDO_COUNT) {
        memmove(history, history + 1, sizeof(history) - sizeof(history[0]));
        history_done--;
    }
    history[history_done].plan = view.plan;
    history[history_done].day = day;
    history[history_done].slot = slot;
    snprintf(history[history_done].text, sizeof(history[0].text), "%s", text);
    history_count = ++history_done;
    refresh_history();
    replace_plan(plan);
}

static void toggle(int day, int slot)
{
    char text[64];
    plan_t plan = view.plan;
    bool active = !plan_is_active(&plan, day, slot);
    view.slot = slot;
    plan.active[day] ^= 1 << slot;
    snprintf(text, sizeof(text), "%s : %s %s", day_names[day], slot_names[slot], active ? "choisi" : "retiré");
    change_plan(&plan, day, slot, text);
    printf("TOGGLE day %d %s %s\n", day, slot_names[slot], active ? "on" : "off");
}

// Annule ou rétablit une action, et montre le jour où son effet se voit.
static void step_history(bool back)
{
    if (back ? !history_done : history_done == history_count) {
        return;
    }
    int entry = back ? --history_done : history_done++;
    plan_t plan = history[entry].plan;
    history[entry].plan = view.plan;
    int day = history[entry].day, slot = history[entry].slot;
    if (day < 0) {
        // Une heure change tous les jours : on reste sur le jour affiché si la plage y est choisie.
        day = view.day;
        for (int i = 0; i < DAY_COUNT && !plan_is_active(&plan, day, slot); i++) {
            day = plan_is_active(&plan, i, slot) ? i : day;
        }
    }
    view.day = day;
    refresh_history();
    replace_plan(&plan);
    printf("%s %s\n", back ? "UNDO" : "REDO", history[entry].text);
}

// Réglage d'une heure --------------------------------------------------------------------

static bool next_touch(touch_sample_t *sample, int timeout_ms)
{
    if (!touch_next(sample, timeout_ms)) {
        return false;
    }
    paint_from_screen(&sample->x, &sample->y);
    // Doigt posé, le GT911 donne un point toutes les 20 ms environ : un trou plus long est une perte.
    int gap_ms = (sample->at_us - stats.last_us) / 1000;
    if (sample->down && stats.samples++ && gap_ms > stats.longest_gap_ms) {
        stats.longest_gap_ms = gap_ms;
    }
    stats.last_us = sample->at_us;
    return true;
}

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

typedef enum { STROKE_CURVE, STROKE_POPUP, STROKE_RINGS } stroke_kind_t;
typedef struct {
    stroke_kind_t kind;
    dial_t dial;
    popup_t popup;
    trace_t trace;
} stroke_t;

static int stroke_value(const stroke_t *stroke)
{
    return stroke->kind == STROKE_CURVE   ? stroke->dial.value
           : stroke->kind == STROKE_POPUP ? stroke->popup.value
                                          : stroke->trace.value;
}

static void stroke_move(stroke_t *stroke, const touch_sample_t *sample)
{
    if (stroke->kind == STROKE_CURVE) {
        dial_move(&stroke->dial, &curve_settings, sample->x, sample->y, sample->at_us);
    } else if (stroke->kind == STROKE_POPUP) {
        popup_move(&stroke->popup, sample->x, sample->y, sample->at_us);
    } else {
        trace_move(&stroke->trace, sample->x, sample->y);
    }
}

// Le même suivi, au rythme de la file d'actions du produit (ticket #15). Un dessin est déjà en cours au début.
static int follow_stroke_paced(stroke_t *stroke, int shown, touch_sample_t *sample)
{
    static action_queue_t queue;
    action_t action;
    int pushed = shown, drawings = 0;
    bool drawing = true;
    action_queue_init(&queue);
    action_queue_drawing_started(&queue);
    while (!failed) {
        while (next_touch(sample, 0) && sample->down) {
            stroke_move(stroke, sample);
            if (stroke_value(stroke) != pushed) {
                pushed = stroke_value(stroke);
                action_queue_push(&queue, (action_t){.role = ACTION_REPEATED, .value = pushed});
            }
        }
        if (!sample->down) {
            action_queue_push(&queue, (action_t){.role = ACTION_RELEASED});
        }
        if (drawing && screen_is_idle()) {
            drawing = false;
            action_queue_push(&queue, (action_t){.role = ACTION_DRAWN});
        }
        while (action_queue_pop(&queue, &action, 1)) {
            if (action.role == ACTION_REPEATED && action.value != shown) {
                shown = view.value = action.value;
                action_queue_drawing_started(&queue);
                compose();
                flush();
                drawing = true;
                drawings++;
            }
        }
        if (!sample->down) {
            break;
        }
        vTaskDelay(1);
    }
    int aimed = stroke_value(stroke);
    printf("LIFT %d drawings, finger at %d:%02d, kept %d:%02d\n", drawings, aimed / 60,
           aimed % 60, shown / 60, shown % 60);
    touched_us = sample->at_us;
    return shown;
}

// Suit le doigt jusqu'au lever. La valeur retenue est la dernière envoyée à l'écran (SAI-02).
static int follow_stroke(stroke_t *stroke, int shown, touch_sample_t *sample)
{
    if (view.trial.paced) {
        return follow_stroke_paced(stroke, shown, sample);
    }
    int composed = shown;
    while (!failed) {
        while (next_touch(sample, 0) && sample->down) {
            stroke_move(stroke, sample);
        }
        if (!sample->down) {
            break;
        }
        // On compose pendant que l'écran finit le dessin précédent.
        if (stroke_value(stroke) != composed) {
            composed = view.value = stroke_value(stroke);
            compose();
        }
        if (composed != shown && screen_is_idle()) {
            flush();
            shown = composed;
        }
        vTaskDelay(1);
    }
    touched_us = sample->at_us;
    view.value = shown;
    return shown;
}

static void show_value(int value)
{
    view.value = value;
    redraw();
}

static bool is_on_dial(const touch_sample_t *sample)
{
    return hypotf(sample->x - view.rings.center_x, sample->y - view.rings.center_y) <=
           DIAL_RADIUS + DIAL_MARGIN;
}

// Le cadran s'ouvre sous le doigt et reste ouvert un moment. Rend vrai si l'on a touché ailleurs :
// `sample` contient alors ce toucher.
static bool run_dial(touch_sample_t *sample, int *shown)
{
    static stroke_t stroke;
    epd_rect_t area = view_content(&view);
    const int reach = DIAL_RADIUS + 8;
    view.rings = (rings_t){
        .center_x = clamp(sample->x, area.x + reach, area.x + area.w - reach),
        .center_y = clamp(sample->y, area.y + reach, area.y + area.h - reach),
        .center_px = 45, .hours_px = 112, .minutes_px = 170,
    };
    view.dial_open = true;
    int before = *shown;
    stroke.kind = STROKE_POPUP;
    popup_begin(&stroke.popup, &view.rings, DIAL_PAUSE_MS, sample->x, sample->y, before);
    show_value(before);
    *shown = follow_stroke(&stroke, before, sample);
    // Un trait vif, lâché sur une heure avant tout dessin, choisit cette heure.
    popup_end(&stroke.popup);
    if (view.trial.keeps_flick && *shown == before && stroke.popup.value != before) {
        *shown = stroke.popup.value;
        show_value(*shown);
    }
    while (!failed) {
        bool again = false;
        int64_t from = esp_timer_get_time();
        while (!again && esp_timer_get_time() - from < DIAL_OPEN_US) {
            again = next_touch(sample, POLL_MS) && sample->down;
        }
        if (!again) {
            return false;
        }
        if (!is_on_dial(sample)) {
            return true;
        }
        stroke.kind = STROKE_RINGS;
        trace_begin(&stroke.trace, &view.rings, *shown);
        trace_move(&stroke.trace, sample->x, sample->y);
        // Un appui plus court qu'un dessin a donc un effet.
        if (stroke.trace.value != *shown) {
            *shown = stroke.trace.value;
            show_value(*shown);
        }
        *shown = follow_stroke(&stroke, *shown, sample);
    }
    return false;
}

static void finish_edit(int value)
{
    view.value = value;
    plan_t plan = view_shown_plan(&view);
    view.editing = view.dial_open = false;
    span_t span = plan.slots[view.slot], old = view.plan.slots[view.slot];
    if (span.start == old.start && span.end == old.end) {
        return;
    }
    char text[64], from[16], to[16];
    view_format_time(from, sizeof(from), span.start);
    view_format_time(to, sizeof(to), span.end);
    snprintf(text, sizeof(text), "%s : %s à %s", slot_names[view.slot], from, to);
    change_plan(&plan, -1, view.slot, text);
}

// Rend vrai si un autre toucher a mis fin au réglage : `sample` le contient.
static bool edit_time(const target_t *target, touch_sample_t *sample)
{
    static stroke_t stroke;
    int64_t start = sample->at_us;
    view.slot = target->slot;
    span_t span = view.plan.slots[target->slot];
    view.editing = true;
    view.confirm = CONFIRM_NONE;
    view.editing_end = target->kind == TARGET_END;
    view.before = view.editing_end ? span.end : span.start;
    int shown = view.before % DAY_END;
    bool elsewhere = false;
    if (view.trial.control == CONTROL_DIAL) {
        elsewhere = run_dial(sample, &shown);
    } else {
        stroke.kind = STROKE_CURVE;
        dial_begin(&stroke.dial, sample->x, sample->y, shown);
        show_value(shown);
        shown = follow_stroke(&stroke, shown, sample);
    }
    printf("QUEUE %d, flick %s\n", view.trial.paced, view.trial.keeps_flick ? "kept" : "dropped");
    printf("EDIT %s %s %d:%02d to %d:%02d in %.1f s\n", slot_names[target->slot],
           view.editing_end ? "end" : "start", view.before / 60, view.before % 60, shown / 60,
           shown % 60, (touched_us - start) / 1e6);
    finish_edit(shown);
    redraw();
    return elsewhere;
}

// Toucher --------------------------------------------------------------------------------

static void change_option(int index)
{
    int choice = 0;
    while (choice < options[index].count - 1 &&
           options[index].choices[choice] != *options[index].value) {
        choice++;
    }
    *options[index].value = options[index].choices[(choice + 1) % options[index].count];
    if (options[index].restarts) {
        restart_trial();
    }
    redraw();
}

static void log_page(void)
{
    const trial_t *trial = &view.trial;
    printf("PAGE choice %d count %d control %d slots %d delay %d today %d clock %d plug %d time %d battery %d\n", trial->choice,
           trial->slot_count, trial->control, trial->slot_set, trial->delay_s, trial->today, trial->clock,
           trial->plug, trial->time_checked, trial->battery);
}

static void close_menu(void)
{
    view.in_menu = false;
    view.trying = TRY_NONE;
    failed_tries = 0;
    simulate_plug();
    wake();
    if (view.trial.plug == PLUG_UNREACHABLE) {
        view.sync = SYNC_FAILED;
        view.confirm = CONFIRM_NONE;
        view.message[0] = 0;
    } else if (view.sync == SYNC_FAILED) {
        // La prise répond de nouveau : on n'envoie que si un choix l'attendait.
        view.sync = SYNC_DONE;
        if (!plug_is_current()) {
            start_sync();
        }
    }
    log_page();
    redraw_all();
}

static void confirm(confirm_t what)
{
    view.confirm = what;
    redraw();
    confirm_us = esp_timer_get_time();
}

static void start_action(try_t action)
{
    if (view.trying) {
        return;
    }
    view.trying = action;
    view.confirm = CONFIRM_NONE;
    trying_us = esp_timer_get_time();
    printf("TRY %d\n", action);
}

// Fin simulée de l'action.
static void finish_action(void)
{
    try_t tried = view.trying;
    view.trying = TRY_NONE;
    if (tried == TRY_SWITCH) {
        view.plug_on = !view.plug_on;
        view.trial.plug = PLUG_ANSWERS;
        printf("SWITCHED %s\n", view.plug_on ? "on" : "off");
        confirm(view.plug_on ? CONFIRM_ON : CONFIRM_OFF);
        return;
    }
    if (failed_tries++ < FAILED_TRIES) {
        printf("TRY failed\n");
        redraw();
        return;
    }
    failed_tries = 0;
    printf("TRY done\n");
    if (tried == TRY_TIME) {
        view.trial.time_checked = 1;
    } else {
        view.trial.plug = PLUG_ANSWERS;
    }
    // Un bandeau que l'utilisateur a fermé ne revient pas de lui-même.
    view.notice = view.notice ? find_notice() : NOTICE_NONE;
    if (tried == TRY_TIME) {
        redraw();
        return;
    }
    view.sync = SYNC_DONE;
    if (!plug_is_current() || output_changes()) {
        start_sync();
        redraw();
    } else {
        confirm(CONFIRM_ANSWERS);
    }
}

static void handle_touch(touch_sample_t *sample)
{
    if (view.asleep) {
        // En veille, le toucher ne répond pas : seule la molette réveille.
        while (sample->down && next_touch(sample, 200)) {
        }
        return;
    }
    target_t target = view_find_target(sample->x, sample->y);
    // Ignorer une situation, c'est toucher ailleurs que son bouton. Sauf si la prise est inaccessible.
    bool ignores = view.notice && view.notice != NOTICE_PLUG && target.kind != TARGET_RETRY && !view.in_menu;
    bool needs_redraw = view.message[0] || ignores;
    view.message[0] = 0;
    if (ignores) {
        view.notice = NOTICE_NONE;
        printf("IGNORED\n");
    }
    int64_t down_us = sample->at_us;
    int x = sample->x, y = sample->y, kind = target.kind;
    memset(&stats, 0, sizeof(stats));
    stats.last_us = down_us;
    stats.samples = 1;
    switch (target.kind) {
    case TARGET_NONE:
    case TARGET_BAND:
        if (needs_redraw) {
            redraw();
        }
        break;
    case TARGET_START:
    case TARGET_END:
        // Toucher une autre heure ferme le cadran et l'ouvre à cet endroit. Ailleurs, il se ferme.
        while ((target.kind == TARGET_START || target.kind == TARGET_END) &&
               edit_time(&target, sample)) {
            target = view_find_target(sample->x, sample->y);
        }
        break;
    case TARGET_TOGGLE:
        toggle(target.day, target.slot);
        redraw();
        break;
    case TARGET_UNDO:
    case TARGET_REDO:
        step_history(target.kind == TARGET_UNDO);
        redraw();
        break;
    case TARGET_RETRY:
        start_action(view.sync == SYNC_FAILED ? TRY_PLUG : TRY_TIME);
        redraw();
        break;
    case TARGET_SWITCH:
        start_action(TRY_SWITCH);
        redraw();
        break;
    case TARGET_CODE:
        view.sheet_code = true;
        redraw();
        break;
    case TARGET_DAY:
        view.day = target.day;
        redraw();
        break;
    case TARGET_OPTION:
        change_option(target.slot);
        break;
    case TARGET_RESET:
        restart_trial();
        close_menu();
        break;
    }
    int shown_ms = (esp_timer_get_time() - down_us) / 1000;
    // Un appui n'a qu'un effet : on attend le lever, si le réglage d'une heure ne l'a pas déjà lu.
    while (sample->down && next_touch(sample, 200)) {
    }
    touched_us = esp_timer_get_time();
    printf("TOUCH %d,%d target %d, sent to the screen after %d ms\n", x, y, kind, shown_ms);
    log_stats();
}

// Molette --------------------------------------------------------------------------------

static bool init_wheel(void)
{
    gpio_config_t config = {
        .pin_bit_mask = BIT64(PIN_WHEEL_UP) | BIT64(PIN_WHEEL_PRESS) | BIT64(PIN_WHEEL_DOWN),
        .mode = GPIO_MODE_INPUT,
    };
    return gpio_config(&config) == ESP_OK;
}

// Rend la broche qui vient d'être appuyée, ou -1. Deux lectures identiques valident un appui.
static int read_wheel(void)
{
    static const int pins[] = {PIN_WHEEL_UP, PIN_WHEEL_PRESS, PIN_WHEEL_DOWN};
    static int candidate = -1, held = -1;
    int pressed = -1;
    for (int i = 0; i < 3; i++) {
        pressed = gpio_get_level(pins[i]) ? pressed : pins[i];
    }
    bool changed = pressed == candidate && pressed != held;
    candidate = pressed;
    if (!changed) {
        return -1;
    }
    held = pressed;
    return pressed;
}

static void handle_wheel(int pin)
{
    touched_us = esp_timer_get_time();
    if (view.asleep) {
        // Comme sur le vrai contrôleur, la molette réveille d'abord.
        view.asleep = false;
        wake();
        redraw();
        return;
    }
    if (pin == PIN_WHEEL_PRESS) {
        if (view.in_menu) {
            close_menu();
        } else {
            view.in_menu = true;
            redraw_all();
        }
    } else if (!view.in_menu && view.sheet_open != (pin == PIN_WHEEL_UP)) {
        // Vers le haut ouvre la feuille, vers le bas la ferme. Répéter le même geste ne fait rien.
        view.sheet_open = pin == PIN_WHEEL_UP;
        view.sheet_code = false;
        view.message[0] = 0;
        if (view.notice != NOTICE_PLUG) {
            view.notice = NOTICE_NONE;
        }
        printf("SHEET %s\n", view.sheet_open ? "open" : "closed");
        redraw();
    }
}

// Boucle ---------------------------------------------------------------------------------

// Fait avancer la temporisation, l'envoi, la confirmation, les messages et le jour affiché.
static void tick(int64_t now)
{
    if (view.in_menu) {
        return;
    }
    if (view.sync == SYNC_WAITING) {
        if (now - sync_us >= view.trial.delay_s * INT64_C(1000000)) {
            view.sync = SYNC_SENDING;
            sync_us = now;
            redraw();
        }
    } else if (view.sync == SYNC_SENDING && now - sync_us >= SENDING_US) {
        // On ne commande la prise que si l'état prévu change (SAI-11).
        bool on = view_planned_on(&view, &view.plan), switches = output_changes() && on != view.plug_on;
        view.plug_on = switches ? on : view.plug_on;
        view.applied = view.plan;
        view.sync = SYNC_DONE;
        view.message[0] = 0;
        printf("%s\n", view.only_reads ? "READ" : "SENT");
        confirm(switches ? on ? CONFIRM_ON : CONFIRM_OFF : view.only_reads ? CONFIRM_ANSWERS : CONFIRM_SAVED);
    }
    if (view.trying && now - trying_us >= TRYING_US) {
        finish_action();
    }
    if (view.confirm && now - confirm_us >= CONFIRM_US) {
        view.confirm = CONFIRM_NONE;
        redraw();
    }
    int day = plan_shown_day(&view.plan, view.trial.clock);
    if (!view.asleep && now - touched_us >= SLEEP_US) {
        view.day = day;
        view.asleep = true;
        view.notice = NOTICE_NONE;
        view.confirm = CONFIRM_NONE;
        view.sheet_open = view.sheet_code = false;
        clear_history();
        printf("ASLEEP\n");
        redraw();
    }
}

static void run(void)
{
    paint_turn(TURN_PORTRAIT);
    restart_trial();
    redraw_all();
    touch_flush();
    printf("RING ready\n");
    while (!failed) {
        touch_sample_t sample;
        if (next_touch(&sample, POLL_MS)) {
            if (sample.down) {
                handle_touch(&sample);
            }
            continue;
        }
        int pin = read_wheel();
        if (pin >= 0) {
            handle_wheel(pin);
            continue;
        }
        int64_t now = esp_timer_get_time();
        tick(now);
        if (needs_clean && now - touched_us > CLEAN_DELAY_US && screen_is_idle()) {
            failed = failed || !paint_clean();
            needs_clean = false;
        }
    }
    printf("SCREEN FAILED: the screen controller stopped answering\n");
}

void app_main(void)
{
    printf("screen_layouts\n");
    if (!paint_init() || !epd_init()) {
        printf("EPD FAILED: no memory, or no answer from the screen controller\n");
        return;
    }
    if (!touch_init() || !init_wheel()) {
        printf("TOUCH FAILED: no answer from the touch controller or the wheel\n");
        return;
    }
    printf("CALIBRATION %s\n", touch_load_calibration() ? "loaded" : "missing");
    do {
        failed = false;
        run();
    } while (epd_init());
    printf("EPD FAILED: no answer after a restart\n");
}
