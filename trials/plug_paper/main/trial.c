// SPDX-License-Identifier: MPL-2.0
#include "trial.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Réglages.
#define TIMEZONE "Europe/Paris"
#define PLAN_START INT64_C(1798707600)  // 2026-12-31 10:00:00 à Paris, donnée à la prise.
#define PLAN_START_S (10 * 3600)
#define PAUSE_MS 10000
#define ATTEMPTS 3
#define RETRY_MS 1000
#define IGNORED_S 4      // Trop près d'un changement prévu, un relevé ne prouve rien.
#define CLOCK_ERROR_S 3  // Écart admis juste après le réglage de l'heure.

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))
#define AT(hour, minute) ((hour) * 60 + (minute))

typedef struct {
    int on, off;  // Minutes depuis 0:00.
} slot_t;

// Vingt tâches, le maximum de la prise : la relecture donne la plus longue réponse possible.
static const slot_t FIRST[TRIAL_JOB_MAX / 2] = {
    {AT(10, 1), AT(10, 2)},   {AT(10, 3), AT(10, 4)},   {AT(10, 5), AT(10, 6)},
    {AT(12, 0), AT(12, 30)},  {AT(10, 10), AT(10, 11)}, {AT(10, 20), AT(11, 30)},
    {AT(15, 0), AT(15, 30)},  {AT(16, 0), AT(16, 30)},  {AT(17, 0), AT(17, 30)},
    {AT(23, 30), AT(23, 45)}};
// Ensuite, une plage est déplacée et une autre effacée, sans toucher au reste.
#define MOVED 3
#define DELETED 4
static const slot_t MOVED_SLOT = {AT(10, 8), AT(10, 9)};

typedef enum { STEP_SWITCH, STEP_SEND, STEP_CHECK, STEP_CHANGE, STEP_CLEAN } step_kind_t;

typedef struct {
    step_kind_t kind;
    int at_s;  // Moment prévu, en secondes après 10:00 à l'heure de la prise. 0 : après une pause.
} step_t;

// Chaque ligne est une session, séparée des autres par une veille profonde.
static const step_t STEPS[] = {
    // Commandes directes : un allumage puis une extinction, dix fois.
    {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0},
    {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0}, {STEP_SWITCH, 0},
    // Tâches programmées : un relevé avant et après chaque changement.
    {STEP_SEND, 0},
    {STEP_CHECK, 45}, {STEP_CHECK, 75}, {STEP_CHECK, 105}, {STEP_CHECK, 135},
    {STEP_CHECK, 165}, {STEP_CHECK, 195}, {STEP_CHECK, 225}, {STEP_CHECK, 255},
    {STEP_CHECK, 285}, {STEP_CHECK, 315}, {STEP_CHECK, 345}, {STEP_CHECK, 375},
    // Plage déplacée à 10:08, plage de 10:10 effacée.
    {STEP_CHANGE, 405},
    {STEP_CHECK, 465}, {STEP_CHECK, 495}, {STEP_CHECK, 525}, {STEP_CHECK, 555},
    {STEP_CHECK, 630},
    // Trente minutes de veille, comme entre deux réveils périodiques (EXE-04). La prise
    // s'allume seule entre-temps.
    {STEP_CHECK, 630 + 1800},
    {STEP_CLEAN, 0},
};

static const trial_port_t *port;
static char response[6144];

int trial_step_count(void)
{
    return COUNT(STEPS);
}

// Messages à la prise ---------------------------------------------------------------------

static bool call(const char *method, const char *params)
{
    esp_err_t error = plug_link_call(method, params, response, sizeof(response));
    if (error != ESP_OK) {
        port->say("%s : aucune réponse valable, erreur 0x%x", method, error);
        return false;
    }
    if (strstr(response, "\"error\":{") != NULL) {
        port->say("%s refusé : %.150s", method, response);
        return false;
    }
    return true;
}

static bool open_link(trial_state_t *state)
{
    for (int i = 1; i <= ATTEMPTS; i++) {
        esp_err_t error = plug_link_connect(&state->address, PLUG_LINK_OPEN);
        if (error == ESP_OK) {
            state->retries += i > 1;
            return true;
        }
        port->say("Connexion, essai %d sur %d : erreur 0x%x", i, ATTEMPTS, error);
        plug_link_disconnect();
        port->wait_ms(RETRY_MS);
    }
    return false;
}

static int64_t number(const char *name)
{
    char key[32];
    snprintf(key, sizeof(key), "\"%s\":", name);
    const char *field = strstr(response, key);
    return field ? atoll(field + strlen(key)) : 0;  // null donne 0.
}

static bool set_switch(bool on)
{
    return call("Switch.Set", on ? "{\"id\":0,\"on\":true}" : "{\"id\":0,\"on\":false}");
}

typedef struct {
    bool on;
    char source[16];
    char power[12];
} output_t;

static void text_after(const char *key, const char *end, char *value, size_t size)
{
    const char *field = strstr(response, key);
    size_t length = field ? strcspn(field + strlen(key), end) : 0;
    length = length < size ? length : size - 1;
    if (field) {
        memcpy(value, field + strlen(key), length);
    }
    value[length] = '\0';
}

static bool read_output(output_t *output)
{
    if (!call("Switch.GetStatus", "{\"id\":0}")) {
        return false;
    }
    output->on = strstr(response, "\"output\":true") != NULL;
    text_after("\"source\":\"", "\"", output->source, sizeof(output->source));
    text_after("\"apower\":", ",}", output->power, sizeof(output->power));
    return output->on || strstr(response, "\"output\":false") != NULL;
}

// Commande la sortie, puis relit ce que la prise en dit.
static bool switch_and_read(bool on)
{
    output_t output = {0};
    bool done = set_switch(on);
    if (on) {
        port->wait_ms(1000);  // Laisse à la prise le temps de mesurer la puissance.
    }
    done = done && read_output(&output) && output.on == on;
    port->say("Ordre %s : la prise annonce %s, origine %s, %s W : %s", on ? "allumer" : "éteindre",
              output.on ? "allumée" : "éteinte", output.source, output.power,
              done ? "OK" : "ÉCHEC");
    return done;
}

static bool set_time(int64_t ms)
{
    char params[48];
    snprintf(params, sizeof(params), "{\"unixtime\":%" PRId64 ".%03d}", ms / 1000,
             (int)(ms % 1000));
    return call("Sys.SetTime", params);
}

// Tâches ----------------------------------------------------------------------------------

static slot_t slot_at(const trial_state_t *state, int index)
{
    return state->changed && index == MOVED ? MOVED_SLOT : FIRST[index];
}

static bool slot_exists(const trial_state_t *state, int index)
{
    return !(state->changed && index == DELETED);
}

static void timespec(char *text, size_t size, int minute)
{
    snprintf(text, size, "\"timespec\":\"0 %d %d * * *\"", minute % 60, minute / 60);
}

// id vaut 0 pour une nouvelle tâche.
static void job_params(char *params, size_t size, int id, int minute, bool on)
{
    char when[40], key[16] = "";
    timespec(when, sizeof(when), minute);
    if (id != 0) {
        snprintf(key, sizeof(key), "\"id\":%d,", id);
    }
    snprintf(params, size,
             "{%s\"enable\":true,%s,\"calls\":[{\"method\":\"Switch.Set\",\"params\":"
             "{\"id\":0,\"on\":%s}}]}",
             key, when, on ? "true" : "false");
}

// Rend l'identifiant de la tâche dans la prise, ou 0.
static int create_job(int minute, bool on)
{
    char params[200];
    job_params(params, sizeof(params), 0, minute, on);
    if (!call("Schedule.Create", params)) {
        return 0;
    }
    // Le premier « id » de la réponse est celui de la requête.
    const char *result = strstr(response, "\"result\"");
    const char *id = result ? strstr(result, "\"id\":") : NULL;
    return id ? atoi(id + 5) : 0;
}

static bool update_job(int id, int minute, bool on)
{
    char params[200];
    job_params(params, sizeof(params), id, minute, on);
    return call("Schedule.Update", params);
}

static bool delete_job(int id)
{
    char params[24];
    snprintf(params, sizeof(params), "{\"id\":%d}", id);
    return call("Schedule.Delete", params);
}

// Isole la tâche suivante de la réponse à Schedule.List, accolades comprises. false : il n'y en
// a plus. La réponse est modifiée : un zéro termine la tâche.
static bool next_job(char **cursor, char **job)
{
    char *start = strchr(*cursor, '{');
    int depth = 0;
    for (char *c = start; c && *c; c++) {
        depth += (*c == '{') - (*c == '}');
        if (depth == 0) {
            *job = start;
            *cursor = c + 1;
            if (**cursor != '\0') {
                *(*cursor)++ = '\0';
            }
            return true;
        }
    }
    return false;
}

// Relit la programmation dans la prise et la compare, tâche par tâche, à celle attendue.
static bool verify_jobs(const trial_state_t *state)
{
    if (!call("Schedule.List", NULL)) {
        return false;
    }
    int size = strlen(response), expected = 0, matched = 0, read = 0;
    char *cursor = strstr(response, "\"jobs\":["), *job;
    while (cursor && next_job(&cursor, &job)) {
        read++;
        for (int i = 0; i < COUNT(FIRST) * 2; i++) {
            slot_t slot = slot_at(state, i / 2);
            char when[40];
            timespec(when, sizeof(when), i % 2 ? slot.off : slot.on);
            if (slot_exists(state, i / 2) && strstr(job, when) &&
                strstr(job, i % 2 ? "\"on\":false" : "\"on\":true") &&
                strstr(job, "\"enable\":true")) {
                matched++;
            }
        }
    }
    for (int i = 0; i < COUNT(FIRST); i++) {
        expected += slot_exists(state, i) ? 2 : 0;
    }
    bool same = read == expected && matched == expected;
    port->say("Programmation relue : %d tâches, %d conformes sur %d attendues, %d octets : %s", read,
              matched, expected, size, same ? "OK" : "ÉCHEC");
    return same;
}

// Étapes ----------------------------------------------------------------------------------

static bool step_switch(trial_state_t *state)
{
    bool on = switch_and_read(true);
    return switch_and_read(false) && on;
}

static bool step_send(trial_state_t *state)
{
    bool sent = call("Sys.SetConfig",
                     "{\"config\":{\"location\":{\"tz\":\"" TIMEZONE "\"}}}") &&
                call("Schedule.DeleteAll", NULL);
    state->changed = false;
    for (int i = 0; sent && i < COUNT(FIRST) * 2; i++) {
        state->jobs[i] = create_job(i % 2 ? FIRST[i / 2].off : FIRST[i / 2].on, i % 2 == 0);
        sent = state->jobs[i] != 0;
    }
    sent = sent && verify_jobs(state) && set_switch(false);
    // L'heure vient en dernier : l'envoi des tâches ne la retarde pas. On note le saut, pour
    // rendre ensuite son heure à la prise.
    sent = sent && call("Sys.GetStatus", NULL);
    int64_t before = sent ? number("unixtime") : 0;
    state->time_jump_s = before ? before - PLAN_START : 0;
    state->plan_offset_ms = PLAN_START * 1000 - port->now_ms();
    sent = sent && set_time(PLAN_START * 1000) && call("Sys.GetStatus", NULL);
    if (sent) {
        int64_t gap = number("unixtime") - (port->now_ms() + state->plan_offset_ms) / 1000;
        sent = gap >= -CLOCK_ERROR_S && gap <= CLOCK_ERROR_S;
        port->say("Heure relue dans la prise : écart de %" PRId64 " s : %s", gap,
                  sent ? "OK" : "ÉCHEC");
    }
    return sent;
}

static bool step_change(trial_state_t *state)
{
    bool done = update_job(state->jobs[MOVED * 2], MOVED_SLOT.on, true) &&
                update_job(state->jobs[MOVED * 2 + 1], MOVED_SLOT.off, false) &&
                delete_job(state->jobs[DELETED * 2]) && delete_job(state->jobs[DELETED * 2 + 1]);
    state->changed = true;
    return done && verify_jobs(state);
}

static bool step_check(trial_state_t *state)
{
    output_t output;
    if (!read_output(&output) || !call("Sys.GetStatus", NULL)) {
        return false;
    }
    int64_t unixtime = number("unixtime");
    if (unixtime == 0) {
        port->say("La prise a perdu l'heure : ÉCHEC");
        return false;
    }
    // C'est l'heure de la prise qui compte : elle seule déclenche les tâches.
    int second = PLAN_START_S + (int)(unixtime - PLAN_START);
    int64_t gap = unixtime - (port->now_ms() + state->plan_offset_ms) / 1000;
    // L'horloge du M5Paper dérive en veille : on repart de celle de la prise.
    state->plan_offset_ms = unixtime * 1000 - port->now_ms();
    bool wanted = false, started = false, near = false;
    for (int i = 0; i < COUNT(FIRST); i++) {
        if (slot_exists(state, i)) {
            slot_t slot = slot_at(state, i);
            wanted = wanted || (second >= slot.on * 60 && second < slot.off * 60);
            started = started || second >= slot.on * 60;
            near = near || abs(second - slot.on * 60) <= IGNORED_S ||
                   abs(second - slot.off * 60) <= IGNORED_S;
        }
    }
    // « loopback » : c'est bien une tâche de la prise qui a agi, pas une commande.
    bool right = output.on == wanted && (!started || strcmp(output.source, "loopback") == 0);
    port->say("%02d:%02d:%02d à la prise (écart %+" PRId64 " s) : %s, prévu %s, origine %s, %s W : %s",
              second / 3600, second / 60 % 60, second % 60, gap, output.on ? "allumée" : "éteinte",
              wanted ? "allumée" : "éteinte", output.source, output.power,
              right  ? "OK"
              : near ? "ÉCHEC, relevé trop près d'un changement"
                     : "ÉCHEC");
    return right;
}

static bool clean(trial_state_t *state)
{
    bool done = call("Schedule.DeleteAll", NULL);
    // On éteint même si l'effacement a échoué.
    done = switch_and_read(false) && done;
    if (state->time_jump_s != 0) {
        done = call("Sys.GetStatus", NULL) &&
               set_time((number("unixtime") + state->time_jump_s) * 1000) && done;
    }
    done = done && call("Schedule.List", NULL) && strstr(response, "\"timespec\"") == NULL;
    port->say("Remise au propre (tâches effacées, prise éteinte, heure rendue) : %s",
              done ? "OK" : "ÉCHEC");
    return done;
}

bool trial_clean(trial_state_t *state)
{
    bool done = open_link(state) && clean(state);
    plug_link_disconnect();
    return done;
}

void trial_init(const trial_port_t *new_port)
{
    port = new_port;
}

bool trial_begin(trial_state_t *state, const plug_address_t *address)
{
    *state = (trial_state_t){.address = *address};
    bool done = open_link(state) && call("Shelly.GetDeviceInfo", NULL);
    if (done) {
        char version[32];
        text_after("\"ver\":\"", "\"", version, sizeof(version));
        port->say("Prise en firmware %s", version);
        done = call("Sys.GetStatus", NULL);
        port->say("Prise démarrée depuis %" PRId64 " s, heure %s", number("uptime"),
                  number("unixtime") ? "connue" : "inconnue");
    }
    done = done && switch_and_read(true);
    plug_link_disconnect();
    return done;
}

int64_t trial_step(trial_state_t *state)
{
    static bool (*const RUN[])(trial_state_t *) = {[STEP_SWITCH] = step_switch,
                                                   [STEP_SEND] = step_send,
                                                   [STEP_CHECK] = step_check,
                                                   [STEP_CHANGE] = step_change,
                                                   [STEP_CLEAN] = clean};
    step_kind_t kind = STEPS[state->step].kind;
    bool linked = open_link(state);
    if (!linked) {
        port->say("Prise injoignable : ÉCHEC");
    }
    bool done = linked && RUN[kind](state);
    plug_link_disconnect();
    state->checks++;
    state->failures += !done;
    port->say("Étape %d sur %d : %s", state->step + 1, COUNT(STEPS), done ? "OK" : "ÉCHEC");
    state->step++;
    if (kind == STEP_SEND && !done) {
        port->say("Sans programmation complète, les relevés suivants n'ont pas de sens : abandon");
        state->step = COUNT(STEPS) - 1;
    }
    if (state->step == COUNT(STEPS)) {
        return -1;
    }
    int at_s = STEPS[state->step].at_s;
    if (at_s == 0) {
        return PAUSE_MS;
    }
    int64_t left = (PLAN_START + at_s) * 1000 - (port->now_ms() + state->plan_offset_ms);
    return left > 0 ? left : 0;
}
