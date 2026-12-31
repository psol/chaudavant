// SPDX-License-Identifier: MPL-2.0
// Suites au hasard : des gestes, des pannes et du temps qui passe, puis les règles toujours vraies de
// specs/state_machine.md, vérifiées après chaque action.
#include <string.h>

#include "app_scene.h"
#include "deadline.h"
#include "local_time.h"
#include "sim_clock.h"
#include "plug_check.h"
#include "random_runs.h"
#include "unity.h"

static bool is_touch(action_type_t type)
{
    return type <= ACTION_LIFT;
}

static bool saved_equal(const app_saved_t *a, const app_saved_t *b)
{
    const plug_record_t *x = &a->record, *y = &b->record;
    return program_equal(&a->program, &b->program) && a->program.today == b->program.today &&
           program_equal(&a->accepted, &b->accepted) && a->causes == b->causes && a->provisioned == b->provisioned &&
           a->reached == b->reached && a->contact_utc == b->contact_utc && a->wifi_until == b->wifi_until &&
           a->battery_low == b->battery_low && a->verified_at == b->verified_at && a->tried_at == b->tried_at &&
           x->sending == y->sending && x->confirmed == y->confirmed && x->date == y->date &&
           schedule_equal(&x->schedule, &y->schedule) && x->revision == y->revision &&
           x->useful_until == y->useful_until && x->manual_order == y->manual_order && x->off_until == y->off_until;
}

// Les règles, dans l'ordre du document. La dixième est à la fin de chaque suite.
static void check_rules(const app_state_t *old, action_type_t type)
{
    const app_state_t *state = &scene.state;
    const exchange_state_t *exchange = &state->exchange;
    view_t view = scene_view();
    bool unlocked = state->screen.unlocked, dial_closed = old->control.kind == CONTROL_DIAL &&
                    (state->control.kind != CONTROL_DIAL || state->control.slot != old->control.slot ||
                     state->control.end != old->control.end);
    bool modified = !program_equal(&state->program, &old->program);

    if (!unlocked) {
        TEST_ASSERT_TRUE_MESSAGE(state->control.kind == CONTROL_NONE && !state->history.count, "1. Écran verrouillé");
        TEST_ASSERT_TRUE_MESSAGE(old->screen.unlocked || !is_touch(type) || 
                                     (!modified && !scene.effects.start_exchange),
                                 "1. Toucher verrouillé");
    }
    if (app_blocked(old) && is_touch(type) && old->control.kind != CONTROL_DIAL) {
        TEST_ASSERT_FALSE_MESSAGE(modified, "2. Problème bloquant");
    }
    if (!program_equal(&state->program, &state->plug.accepted)) {
        TEST_ASSERT_TRUE_MESSAGE(exchange->phase == EXCHANGE_WAITING || exchange->phase == EXCHANGE_RUNNING ||
                                     app_blocked(state) || state->mode.kind,
                                 "3. Changement oublié");
    }
    if (view.center_text == CENTER_TEXT_SAVED) {
        // Comparé à la prise elle-même, pas à ce que l'état en retient.
        int day = state->plug.record.date - state->program.today;
        schedule_t expected = schedule_for_day(&state->program, day < 0 ? 0 : day);
        // Une correction de l'horloge ou minuit peut passer pendant les 10 secondes de la confirmation.
        TEST_ASSERT_TRUE_MESSAGE(program_equal(&state->program, &state->plug.accepted) &&
                                     (day < 0 || schedule_equal(&expected, &scene.plug.schedule)),
                                 "4. Enregistré à tort");
    }
    // 5 : scene_do vérifie qu'il n'y a jamais deux échanges.
    TEST_ASSERT_EQUAL_INT_MESSAGE(exchange->phase == EXCHANGE_RUNNING, scene.pending, "5. Échange en cours");
    if (unlocked && scene.pending && state->control.kind != CONTROL_DIAL) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(CENTER_TEXT_SYNCING, view.center_text, "6. Échange caché");
    }
    if (dial_closed) {
        span_t span = old->control.span;
        // La dernière heure réglée peut dater de cette action, mais elle ne change pas à la fermeture.
        TEST_ASSERT_TRUE_MESSAGE(state->program.slots[old->control.slot].span.start == span.start &&
                                     state->program.slots[old->control.slot].span.end == span.end,
                                 "7. Heure réglée perdue");
    }
    if (type == ACTION_SLOT || type == ACTION_HOUR) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(app_shown_day(old), app_shown_day(state), "8. Jour affiché");
    }
    if (unlocked && old->chosen_day != DAY_AUTOMATIC && type != ACTION_SERVER_READ) {
        TEST_ASSERT_NOT_EQUAL_MESSAGE(DAY_AUTOMATIC, state->chosen_day, "8. Jour choisi oublié");
    }
    TEST_ASSERT_TRUE_MESSAGE(!state->plug.order || scene.pending, "9. Commande manuelle en retard");

    TEST_ASSERT_TRUE_MESSAGE(!scene.effects.sleep || (!unlocked && !scene.pending && !state->mode.kind), "Veille");
    // La flash simulée n'est écrite que quand la transition le demande.
    app_saved_t saved = app_saved(state);
    TEST_ASSERT_TRUE_MESSAGE(saved_equal(&scene.flash, &saved), "Changement pas enregistré");
    for (int slot = 0; slot < state->program.count; slot++) {
        TEST_ASSERT_TRUE_MESSAGE(span_is_valid(view.program.slots[slot].span), "SAI-08");
    }
    TEST_ASSERT_TRUE_MESSAGE(state->control.kind != CONTROL_SHEET || view.band == BAND_NONE, "Bandeau sur la feuille");
}

// Entre deux échéances, la vue ne change pas (AFF-05).
static void check_deadline(random_t *random)
{
    int64_t left = app_next_deadline(&scene.state) - scene.state.now.ms;
    TEST_ASSERT_TRUE_MESSAGE(left > 0, "Échéance passée");
    app_state_t later = scene.state;
    int64_t ms = random_between(random, 0, (int)left - 1);
    later.now.ms += ms;
    later.now.utc += ms / 1000;
    view_t a = scene_view(), b = app_view(&later);
    TEST_ASSERT_TRUE_MESSAGE(a.center == b.center && a.center_text == b.center_text && a.band == b.band &&
                                 a.band_button == b.band_button && a.plug_line == b.plug_line &&
                                 a.minute == b.minute && a.shown_day == b.shown_day && a.slots_react == b.slots_react,
                             "La vue change avant l'échéance");
}

static void random_action(random_t *random)
{
    action_t action = {.type = random_between(random, 0, ACTION_TYPE_COUNT - 1)};
    int slot = random_between(random, -1, SLOT_MAX);
    slot_request_t request = {.slot = slot, .name = "Balai", .span = {AT(6, 0), AT(7, 0)}};
    switch (action.type) {
    case ACTION_SLOT:
    case ACTION_HOUR:
        action.slot = random_between(random, -1, SLOT_MAX);
        action.end = random_chance(random, 50);
        break;
    case ACTION_DIAL:
        action.minute = random_between(random, -1, 24 * 60);
        action.role = random_chance(random, 50) ? ACTION_REPEATED : ACTION_SINGLE;
        break;
    case ACTION_DAY:
        action.day = random_between(random, 0, DAY_COUNT - 1);
        break;
    case ACTION_BUTTON:
        action.button = random_between(random, 0, BUTTON_COUNT - 1);
        break;
    case ACTION_BATTERY:
        action.charge = random_between(random, 5, 40);
        break;
    case ACTION_MODE_STARTED:
        action.mode = random_between(random, MODE_SLOTS, MODE_PLUG_WIFI);
        break;
    case ACTION_CORRECTION_STARTED: // Une réponse d'un ancien échange.
    case ACTION_EXCHANGE_FAILED:
        action.exchange.number = scene.state.exchange.number - 1;
        break;
    case ACTION_SERVER_READ: // Le serveur n'est lu que pendant un échange.
        if (scene.clock_lost && !scene.pending) {
            return;
        }
        break;
    case ACTION_EXCHANGE_DONE:
        return; // scene_answer s'en charge.
    case ACTION_SLOT_ADDED:
    case ACTION_SLOT_RENAMED:
    case ACTION_SLOT_REMOVED:
        scene.slot_request = request;
        break;
    default:
        break;
    }
    scene_do(action);
}

// Un bouton que l'écran montre vraiment : au hasard, on en touche trop peu.
static void touch_shown_button(random_t *random)
{
    view_t view = scene_view();
    button_t button = view.band_button;
    if (view.control == CONTROL_SHEET) {
        button = random_chance(random, 50) ? view.plug_button : random_chance(random, 50) ? BUTTON_UNDO : BUTTON_REDO;
    }
    scene_do((action_t){.type = ACTION_BUTTON, .button = button});
}

// Un réglage au cadran, avec le doigt qui reste parfois posé.
static void turn_dial(random_t *random)
{
    int slot = random_between(random, 0, SLOT_MAX - 1);
    scene_do((action_t){.type = ACTION_HOUR, .slot = slot, .end = random_chance(random, 50)});
    for (int i = random_between(random, 1, 3); i > 0; i--) {
        int minute = random_between(random, 0, 24 * 60);
        scene_do((action_t){.type = ACTION_DIAL, .role = ACTION_REPEATED, .minute = minute});
    }
    if (random_chance(random, 50)) {
        scene_do_type(ACTION_LIFT);
    }
}

static void answer(random_t *random)
{
    if (!scene.pending) {
        return;
    }
    bool mode = scene.state.mode.kind;
    if (random_chance(random, 75)) {
        if (random_chance(random, 10)) { // Quelqu'un d'autre change la prise.
            scene.plug.schedule.count = 0;
            scene.plug.revision++;
        }
        scene_answer();
        if (scene.request.plug && !scene.pending && !scene.plug.ignores_sending && !mode) {
            // Ce que montre l'écran est ce que fait la prise (AFF-03).
            TEST_ASSERT_EQUAL_INT_MESSAGE(scene.plug.on, app_plug_is_on(&scene.state), "AFF-03");
        }
    } else {
        scene_fail(!scene.request.plug || scene.clock_lost);
    }
}

// Une coupure a parfois arrêté l'horloge : elle repart en 2000, jusqu'à la réponse du serveur.
static void lose_clock(random_t *random)
{
    if (!scene.clock_lost && random_chance(random, 15)) {
        int64_t lost = (scene.now.utc - sim_paris_ms(2000, 1, 1, 0, 0, 0) / 1000) / 60 * 60;
        scene_shift_clock(-lost);
        scene.clock_lost = lost;
    }
}

static void one_run(random_t *random)
{
    scene_init();
    scene.check = check_rules;
    // Partout dans la journée, y compris près de minuit et des changements d'heure.
    const int DAYS[][2] = {{1, 13}, {3, 27}, {10, 30}};
    const int *day = DAYS[random_between(random, 0, 2)];
    scene.now.utc = sim_paris_ms(2027, day[0], day[1], random_between(random, 0, 23), random_between(random, 0, 59),
                                 random_between(random, 0, 59)) / 1000;
    scene.flash.verified_at = scene.now.utc - random_between(random, 0, 30 * 3600);
    if (random_chance(random, 10)) {
        scene.flash = (app_saved_t){0};
    }
    lose_clock(random);
    scene_wake(random_chance(random, 80) ? ACTION_WOKEN_BY_WHEEL : ACTION_WOKEN_BY_CLOCK);
    for (int i = 0; i < 80; i++) {
        int kind = random_between(random, 0, 99);
        if (kind < 45) {
            random_action(random);
        } else if (kind < 55) {
            turn_dial(random);
        } else if (kind < 65) {
            touch_shown_button(random);
        } else if (kind < 80) {
            answer(random);
        } else if (kind < 82) {
            scene_press_plug_button();
        } else if (kind < 83) {
            scene.plug.ignores_sending ^= true;
        } else if (kind < 84) {
            if (!scene.clock_lost) {
                scene_shift_clock(random_between(random, -100000, 100000));
                scene_do_type(ACTION_SERVER_READ);
            }
        } else if (kind < 86) {
            if (scene.effects.sleep) { // Le contrôleur s'éteint vraiment, puis se réveille.
                lose_clock(random);
                scene_wake(random_chance(random, 50) ? ACTION_WOKEN_BY_WHEEL : ACTION_WOKEN_BY_CLOCK);
            }
        } else {
            const int WAITS[] = {300, 2000, 10000, 45000, 130000, 1900000};
            scene_wait(WAITS[random_between(random, 0, 5)]);
            scene_do_type(ACTION_TIME);
        }
        check_deadline(random);
    }
    // 10. Sans geste, il finit par dormir, même si la prise ne répond jamais.
    int64_t end = scene.now.ms + 40 * MINUTE_MS;
    while (!scene.effects.sleep) {
        TEST_ASSERT_TRUE_MESSAGE(scene.now.ms < end, "10. Ne dort jamais");
        scene_wait(app_next_deadline(&scene.state) - scene.now.ms);
    }
}

static void test_rules_that_are_always_true(void)
{
    random_runs(2000, one_run);
}

void setUp(void)
{
}

void tearDown(void)
{
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rules_that_are_always_true);
    return UNITY_END();
}
