// SPDX-License-Identifier: MPL-2.0
// La table complète : chaque action, dans chaque situation, y compris quand il ne doit rien se passer. Une action
// ajoutée sans colonne, ou une situation à qui il manque un résultat, fait échouer le test.
#include <stdio.h>
#include <string.h>

#include "app_scene.h"
#include "unity.h"

// Les situations ----------------------------------------------------------------------------------------

static void locked(void)
{
    scene_wake(ACTION_WOKEN_BY_CLOCK);
    scene_answer();
}

static void locked_running(void)
{
    scene_wake(ACTION_WOKEN_BY_CLOCK);
}

static void idle(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    scene_wait(CONFIRMATION_MS);
}

static void waiting(void)
{
    idle();
    scene_touch_day(2);
    scene_touch_slot(LONG);
}

static void running(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
}

static void confirmed(void)
{
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
}

static void dial(void)
{
    idle();
    scene_touch_hour(MUSIQUE, false);
}

static void dial_moved(void)
{
    dial();
    scene_turn_dial(AT(18, 30));
}

static void sheet(void)
{
    idle();
    scene_do_type(ACTION_WHEEL_UP);
}

static void sheet_waiting(void)
{
    waiting();
    scene_do_type(ACTION_WHEEL_UP);
}

static void sheet_running(void)
{
    running();
    scene_do_type(ACTION_WHEEL_UP);
}

static void silent(void)
{
    running();
    scene_fail(false);
}

static void silent_sheet(void)
{
    silent();
    scene_do_type(ACTION_WHEEL_UP);
}

static void silent_dial(void)
{
    running();
    scene_touch_hour(MUSIQUE, false);
    scene_turn_dial(AT(18, 30));
    scene_fail(false);
}

static void problem(void)
{
    idle();
    scene_do((action_t){.type = ACTION_BATTERY, .charge = BATTERY_LOW});
    scene_do_type(ACTION_ELSEWHERE);
}

static void effect(void)
{
    idle();
    scene_touch_slot(OBJECTIF);
}

static void mode(void)
{
    idle();
    scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = MODE_PROVISIONING});
}

static void mode_running(void)
{
    running();
    scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = MODE_PROVISIONING});
}

// Les actions : les colonnes de la table ------------------------------------------------------------------

static const slot_request_t REQUEST = {.slot = LONG, .name = "Balai", .span = {AT(6, 0), AT(7, 0)}};

static const action_t ACTIONS[] = {
    {.type = ACTION_SLOT, .slot = TIGRE},
    {.type = ACTION_HOUR, .slot = TIGRE, .end = true},
    {.type = ACTION_DIAL},
    {.type = ACTION_DAY, .day = 4},
    {.type = ACTION_BUTTON, .button = BUTTON_UNDO},
    {.type = ACTION_BUTTON, .button = BUTTON_REDO},
    {.type = ACTION_BUTTON, .button = BUTTON_TURN_ON},
    {.type = ACTION_BUTTON, .button = BUTTON_TURN_OFF},
    {.type = ACTION_BUTTON, .button = BUTTON_TURN_BACK_ON},
    {.type = ACTION_BUTTON, .button = BUTTON_RETRY},
    {.type = ACTION_BUTTON, .button = BUTTON_LOCK},
    {.type = ACTION_ELSEWHERE},
    {.type = ACTION_LIFT},
    {.type = ACTION_WHEEL_UP},
    {.type = ACTION_WHEEL_DOWN},
    {.type = ACTION_TIME},
    {.type = ACTION_SERVER_READ},
    {.type = ACTION_SERVER_SILENT},
    {.type = ACTION_CORRECTION_STARTED},
    {.type = ACTION_EXCHANGE_DONE},
    {.type = ACTION_EXCHANGE_FAILED},
    {.type = ACTION_WOKEN_BY_WHEEL},
    {.type = ACTION_WOKEN_BY_CLOCK},
    {.type = ACTION_BATTERY, .charge = BATTERY_LOW},
    {.type = ACTION_SCREEN_DRAWN},
    {.type = ACTION_DIAL_SHOWN, .minute = AT(18, 40)},
    {.type = ACTION_SAVE_FAILED},
    {.type = ACTION_SLOT_ADDED},
    {.type = ACTION_SLOT_RENAMED},
    {.type = ACTION_SLOT_REMOVED},
    {.type = ACTION_MODE_STARTED, .mode = MODE_ENTRY},
    {.type = ACTION_MODE_ENDED},
    {.type = ACTION_PLUG_PROVISIONED},
};
#define ACTION_COUNT (sizeof ACTIONS / sizeof ACTIONS[0])

// Ce qui change dans l'état, une lettre par changement. Un point : rien.
//     U déverrouillé   L verrouillé
//     D cadran ouvert ou déplacé   S feuille   N aucun contrôle   H heure du cadran
//     P programme   J jour choisi   I problème ignoré   E effet immédiat annoncé   e il ne l'est plus
//     W en attente   R nouvel échange   C confirmé   A aucun échange   O commande notée   w compte comme le réveil
//     B prise inaccessible   K corrige la prise   F batterie faible   f à recommencer en flash   T essai du serveur
//     M mode commencé   m mode fini   V nouvelle prise
static void describe(const app_state_t *a, const app_state_t *b, char *text)
{
    const struct {
        bool changed;
        char letter;
    } CHANGES[] = {
        {!a->screen.unlocked && b->screen.unlocked, 'U'},
        {a->screen.unlocked && !b->screen.unlocked, 'L'},
        {b->control.kind == CONTROL_DIAL &&
             (a->control.kind != CONTROL_DIAL || a->control.slot != b->control.slot), 'D'},
        {a->control.kind != CONTROL_SHEET && b->control.kind == CONTROL_SHEET, 'S'},
        {a->control.kind != CONTROL_NONE && b->control.kind == CONTROL_NONE, 'N'},
        {a->control.kind == CONTROL_DIAL && b->control.kind == CONTROL_DIAL && a->control.slot == b->control.slot &&
             a->control.span.start != b->control.span.start, 'H'},
        {!program_equal(&a->program, &b->program), 'P'},
        {a->chosen_day != b->chosen_day, 'J'},
        {b->alerts.ignored & ~a->alerts.ignored, 'I'},
        {!a->alerts.effect && b->alerts.effect, 'E'},
        {a->alerts.effect && !b->alerts.effect, 'e'},
        {b->exchange.phase == EXCHANGE_WAITING && a->exchange.phase != EXCHANGE_WAITING, 'W'},
        {a->exchange.number != b->exchange.number, 'R'},
        {b->exchange.phase == EXCHANGE_CONFIRMED && a->exchange.phase != EXCHANGE_CONFIRMED, 'C'},
        {b->exchange.phase == EXCHANGE_NONE && a->exchange.phase != EXCHANGE_NONE, 'A'},
        {!a->plug.order && b->plug.order, 'O'},
        {a->exchange.number == b->exchange.number && !a->exchange.at_wake_up && b->exchange.at_wake_up, 'w'},
        {a->plug.reached && !b->plug.reached, 'B'},
        {!a->plug.record.sending && b->plug.record.sending, 'K'},
        {!a->battery.low && b->battery.low, 'F'},
        {!a->save_failed && b->save_failed, 'f'},
        {a->clock.tried_at != b->clock.tried_at, 'T'},
        {!a->mode.kind && b->mode.kind, 'M'},
        {a->mode.kind && !b->mode.kind, 'm'},
        {a->plug.record.confirmed && !b->plug.record.confirmed, 'V'},
    };
    size_t length = 0;
    for (size_t i = 0; i < sizeof CHANGES / sizeof CHANGES[0]; i++) {
        if (CHANGES[i].changed) {
            text[length++] = CHANGES[i].letter;
        }
    }
    strcpy(text + length, length ? "" : ".");
}

#define HEADER                                                                                                        \
    "slot hour dial day undo redo on off back retry lock else lift up down " \
    "time read silent corr done fail wheel clock batt drawn shown save add ren rem mode end plug"

static const struct {
    const char *name;
    void (*go)(void);
    const char *results;
} ROWS[] = {
    {"verrouillé, au repos", locked,
     ". . . . . . . . . . . . . UR UR . "
     "T T . . . UR R F . . . . . . M . ."},
    {"verrouillé, échange en cours", locked_running,
     ". . . . . . . . . . . . . Uw Uw . "
     "T T K A AB Uw . F . . f . . . M . ."},
    {"déverrouillé", idle,
     "PJW DJ . J . . . . . R . . . S . . "
     "T T . . . . R F . . f . . . LM . ."},
    {"en attente", waiting,
     "P D . J . . . . . R . . . S . . "
     "T T . . . . R F . . f . . . LJM . ."},
    {"en cours", running,
     "PJ DJ . J . . . . . . . . . S . . "
     "T T K C AB . . F . . f . . . LM . ."},
    {"confirmé", confirmed,
     "PJW DJA . J . . . . . R . . . S . . "
     "T T . . . . R F . . f . . . LAM . ."},
    {"cadran", dial,
     "N D . N N N N N N N N N . . . . "
     "T T . . . . R F . H f . . . LNJM . ."},
    {"cadran, heure changée", dial_moved,
     "NPW DPW . NPW NPW NPW NPW NPW NPW NPW NPW NPW . . . . "
     "T T . . . . R F . H f . . . LNPJWM . ."},
    {"feuille", sheet,
     ". . . J . . R R R R LN . . . N . "
     "T T . . . . R F . . f . . . LNM . ."},
    {"feuille, en attente", sheet_waiting,
     ". . . J PA . R R R R LNJR . . . N . "
     "T T . . . . R F . . f . . . LNJM . ."},
    {"feuille, en cours", sheet_running,
     ". . . J . . O O O . LN . . . N . "
     "T T K C AB . . F . . f . . . LNM . ."},
    {"prise inaccessible", silent,
     ". . . . . . . . . R . . . S . . "
     "T T . . . . R F . . f . . . LM . ."},
    {"prise inaccessible, feuille", silent_sheet,
     ". . . . . . . . . R LN . . . N . "
     "T T . . . . R F . . f . . . LNM . ."},
    {"prise inaccessible, cadran", silent_dial,
     "NP NP . NP NP NP NP NP NP NP NP NP . . . . "
     "T T . . . . R F . H f . . . LNPJM . ."},
    {"problème annoncé", problem,
     "PJIW DJI I JI I I I I I R I I . SI I . "
     "T T . . . . R . . . f . . . LM . ."},
    {"effet immédiat annoncé", effect,
     "Pe De e Je PeA e e e e R e e . Se e . "
     "T T . . . . R F . . f . . . LJeM . ."},
    {"mode technique", mode,
     ". . . . . . . . . . . . . . . . "
     "T T . . . . . F . . f PW PW PW . Rm V"},
    {"mode technique, échange en cours", mode_running,
     ". . . . . . . . . . . . . . . . "
     "T T K A AB . . F . . f . . . . m ."},
};

static void split(const char *text, char cells[ACTION_COUNT][16])
{
    int length, count = 0;
    for (; sscanf(text, " %*s%n", &length) >= 0 && *text; text += length, count++) {
        TEST_ASSERT_TRUE_MESSAGE(count < (int)ACTION_COUNT, "Un résultat de trop");
        sscanf(text, " %15s", cells[count]);
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(ACTION_COUNT, count, "Il manque un résultat");
}

static void test_every_action_has_a_column(void)
{
    bool types[ACTION_TYPE_COUNT] = {0}, buttons[BUTTON_COUNT] = {[BUTTON_NONE] = true};
    for (size_t i = 0; i < ACTION_COUNT; i++) {
        types[ACTIONS[i].type] = true;
        buttons[ACTIONS[i].type == ACTION_BUTTON ? ACTIONS[i].button : BUTTON_NONE] = true;
    }
    for (int type = 0; type < ACTION_TYPE_COUNT; type++) {
        TEST_ASSERT_TRUE_MESSAGE(types[type], "Une action n'a pas de colonne");
    }
    for (int button = 0; button < BUTTON_COUNT; button++) {
        TEST_ASSERT_TRUE_MESSAGE(buttons[button], "Un bouton n'a pas de colonne");
    }
}

static void test_every_action_in_every_situation(void)
{
    char names[ACTION_COUNT][16];
    split(HEADER, names);
    int failures = 0;
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; row++) {
        char expected[ACTION_COUNT][16];
        split(ROWS[row].results, expected);
        for (size_t i = 0; i < ACTION_COUNT; i++) {
            scene_init();
            ROWS[row].go();
            scene.now.ms += 10;
            action_t action = ACTIONS[i];
            uint32_t number = scene.state.exchange.number;
            exchange_report_t done = {.number = number, .utc = scene.now.utc,
                                       .plug = {.schedule = scene.plug.schedule, .revision = scene.plug.revision,
                                                .source = PLUG_SOURCE_TASK, .has_time = true, .time = scene.now.utc}};
            if (action.type == ACTION_CORRECTION_STARTED || action.type == ACTION_EXCHANGE_DONE ||
                action.type == ACTION_EXCHANGE_FAILED) {
                action.exchange.number = number;
            }
            if (action.type == ACTION_BUTTON && action.button == BUTTON_UNDO) {
                action.change = history_to_undo(&scene.state.history).number;
            } else if (action.type == ACTION_BUTTON && action.button == BUTTON_REDO) {
                action.change = history_to_redo(&scene.state.history).number;
            }
            app_state_t before = scene.state;
            effects_t effects;
            transition_input_t input = {.now = scene.now, .report = &done, .request = &REQUEST,
                                        .name_fits = true};
            transition(&scene.state, &action, &input, &effects);
            char actual[32];
            describe(&before, &scene.state, actual);
            if (strcmp(expected[i], actual)) {
                printf("%s, %s : attendu %s, obtenu %s\n", ROWS[row].name, names[i], expected[i], actual);
                failures++;
            }
        }
    }
    TEST_ASSERT_EQUAL_INT_MESSAGE(0, failures, "Résultats différents de la table");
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
    RUN_TEST(test_every_action_has_a_column);
    RUN_TEST(test_every_action_in_every_situation);
    return UNITY_END();
}
