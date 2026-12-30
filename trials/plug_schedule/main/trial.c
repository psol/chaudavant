// SPDX-License-Identifier: MPL-2.0
#include "trial.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Réglages.
#define TIMEZONE "Europe/Paris"
#define GUARD_S 15            // Relevés juste avant et juste après chaque changement prévu.
#define LONG_GUARD_S 30
#define IGNORED_S 4           // Trop près d'un changement prévu, un relevé ne prouve rien.
#define PERIOD_S 20           // Relevés entre deux changements.
#define LONG_PERIOD_S 1800    // Comme le réveil périodique (EXE-04).
#define ATTEMPTS 3
#define MANUAL_TIMEOUT_S 300
#define UNSET_WATCH_S 150     // Observation de la prise sans heure, après une coupure.
#define DAY_S 86400
#define JOB_MAX 20

typedef struct {
    int on, off;  // Minutes depuis 0:00. La fin peut valoir 24:00.
} slot_t;

#define AT(hour, minute) ((hour) * 60 + (minute))
#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

typedef struct {
    bool on;
    int64_t unixtime;  // 0 : la prise ne connaît pas l'heure.
    int64_t uptime;
    int64_t read_ms;   // Heure simulée au moment où l'état a été lu.
    char source[24];
} sample_t;

static const trial_port_t *port;
static const plug_address_t *target;
static char response[6144];

// L'heure donnée à la prise est celle du Metro plus ce décalage. Elle permet de passer minuit
// ou de changer de jour sans attendre.
static int64_t shift_ms;
static int checks, failures, unreachable;
static bool recording;  // Essai long en cours : les relevés vont en flash.

// Heure ----------------------------------------------------------------------------------

static int64_t plan_ms(void)
{
    return port->now_ms() + shift_ms;
}

static struct tm local(int64_t ms)
{
    time_t seconds = ms / 1000;
    struct tm parts;
    localtime_r(&seconds, &parts);
    return parts;
}

static const char *clock_text(int64_t ms)
{
    static char texts[4][24];
    static int next;
    char *text = texts[next++ % 4];
    struct tm parts = local(ms);
    strftime(text, sizeof(texts[0]), "%d/%m %H:%M:%S", &parts);
    return text;
}

static int second_of_day(int64_t ms)
{
    struct tm parts = local(ms);
    return parts.tm_hour * 3600 + parts.tm_min * 60 + parts.tm_sec;
}

// Attend une heure simulée. false : l'essai est arrêté.
static bool wait_until(int64_t ms)
{
    while (plan_ms() < ms) {
        if (port->stopped()) {
            return false;
        }
        int64_t left = ms - plan_ms();
        port->wait_ms(left < 200 ? (int)left : 200);
    }
    return !port->stopped();
}

// Messages à la prise ---------------------------------------------------------------------

static esp_err_t call(const char *method, const char *params)
{
    esp_err_t error = plug_link_call(method, params, response, sizeof(response));
    if (error == ESP_OK && strstr(response, "\"error\":{") != NULL) {
        port->say("%s refusé : %.150s", method, response);
        return ESP_FAIL;
    }
    return error;
}

static bool connect(void)
{
    for (int i = 0; i < ATTEMPTS && !port->stopped(); i++) {
        if (plug_link_connect(target, PLUG_LINK_OPEN) == ESP_OK) {
            return true;
        }
        plug_link_disconnect();
        port->wait_ms(1000);
    }
    return false;
}

static int64_t number(const char *name, int64_t missing)
{
    char key[32];
    snprintf(key, sizeof(key), "\"%s\":", name);
    const char *field = strstr(response, key);
    if (field == NULL || strncmp(field + strlen(key), "null", 4) == 0) {
        return missing;
    }
    return atoll(field + strlen(key));
}

static void text(const char *name, char *value, size_t size)
{
    char key[32];
    snprintf(key, sizeof(key), "\"%s\":\"", name);
    const char *field = strstr(response, key);
    size_t length = field ? strcspn(field + strlen(key), "\"") : 0;
    length = length < size ? length : size - 1;
    if (field) {
        memcpy(value, field + strlen(key), length);
    }
    value[length] = '\0';
}

static bool read_state(sample_t *sample)
{
    if (call("Switch.GetStatus", "{\"id\":0}") != ESP_OK) {
        return false;
    }
    sample->read_ms = plan_ms();
    sample->on = strstr(response, "\"output\":true") != NULL;
    text("source", sample->source, sizeof(sample->source));
    if (call("Sys.GetStatus", NULL) != ESP_OK) {
        return false;
    }
    sample->unixtime = number("unixtime", 0);
    sample->uptime = number("uptime", -1);
    return true;
}

// Une session courte : la prise est seule entre deux relevés (EXE-01).
static bool take_sample(sample_t *sample)
{
    bool read = connect() && read_state(sample);
    plug_link_disconnect();
    return read;
}

static bool set_time(void)
{
    char params[48];
    int64_t now = plan_ms();
    snprintf(params, sizeof(params), "{\"unixtime\":%" PRId64 ".%03d}", now / 1000,
             (int)(now % 1000));
    return call("Sys.SetTime", params) == ESP_OK;
}

// Écart de la prise, en millisecondes. La prise ne donne que des secondes entières : on guette
// le passage à la suivante.
static bool measure_gap(int64_t *gap, int64_t *uncertainty)
{
    int64_t last = 0, last_ms = 0;
    for (int i = 0; i < 30; i++) {
        int64_t before = plan_ms();
        if (call("Sys.GetStatus", NULL) != ESP_OK) {
            return false;
        }
        int64_t middle = (before + plan_ms()) / 2;
        int64_t value = number("unixtime", 0);
        if (value == 0) {
            port->say("La prise ne connaît pas l'heure");
            return false;
        }
        // Une lecture trop lente peut sauter une seconde : on ne garde que les pas de 1.
        if (last != 0 && value == last + 1) {
            *gap = value * 1000 - (last_ms + middle) / 2;
            *uncertainty = (middle - last_ms) / 2;
            return true;
        }
        last = value;
        last_ms = middle;
    }
    return false;
}

// Programmation --------------------------------------------------------------------------

static bool expected(const slot_t *slots, int count, int second)
{
    for (int i = 0; i < count; i++) {
        if (second >= slots[i].on * 60 && second < slots[i].off * 60) {
            return true;
        }
    }
    return false;
}

static bool create_job(int minute, bool on)
{
    char params[200];
    snprintf(params, sizeof(params),
             "{\"enable\":true,\"timespec\":\"0 %d %d * * *\",\"calls\":[{\"method\":"
             "\"Switch.Set\",\"params\":{\"id\":0,\"on\":%s}}]}",
             minute % 60, minute / 60 % 24, on ? "true" : "false");
    return call("Schedule.Create", params) == ESP_OK;
}

// Remplace la programmation, puis la relit.
static bool send_slots(const slot_t *slots, int count)
{
    bool sent = call("Schedule.DeleteAll", NULL) == ESP_OK;
    for (int i = 0; sent && i < count; i++) {
        sent = create_job(slots[i].on, true) && create_job(slots[i].off, false);
    }
    if (!sent || call("Schedule.List", NULL) != ESP_OK) {
        return false;
    }
    int jobs = 0;
    for (const char *c = response; (c = strstr(c, "\"timespec\"")) != NULL; c++) {
        jobs++;
    }
    port->say("%d tâches enregistrées dans la prise sur %d", jobs, count * 2);
    return jobs == count * 2;
}

static bool set_switch(bool on)
{
    return call("Switch.Set", on ? "{\"id\":0,\"on\":true}" : "{\"id\":0,\"on\":false}") == ESP_OK;
}

// Place l'heure simulée à day jours d'aujourd'hui.
static void plan_at(int day, int hour, int minute, int second)
{
    struct tm parts = local(port->now_ms());
    parts.tm_mday += day;
    parts.tm_hour = hour;
    parts.tm_min = minute;
    parts.tm_sec = second;
    parts.tm_isdst = -1;
    shift_ms = (int64_t)mktime(&parts) * 1000 - port->now_ms();
}

// Remplace la programmation, met la sortie dans l'état voulu, puis règle l'heure. L'heure vient
// en dernier : l'envoi des tâches ne la retarde pas.
static bool prepare(const slot_t *slots, int count, int day, int hour, int minute, int second)
{
    bool ready = connect() &&
                 call("Sys.SetConfig",
                      "{\"config\":{\"location\":{\"tz\":\"" TIMEZONE "\"}}}") == ESP_OK &&
                 send_slots(slots, count);
    plan_at(day, hour, minute, second);
    ready = ready && set_switch(expected(slots, count, second_of_day(plan_ms()))) && set_time();
    plug_link_disconnect();
    if (!ready) {
        failures++;
        port->say("ÉCHEC : préparation impossible");
    } else {
        port->say("Prise mise au %s", clock_text(plan_ms()));
    }
    return ready;
}

static bool jump(int day, int hour, int minute, int second)
{
    bool done = connect();
    plan_at(day, hour, minute, second);
    done = done && set_time();
    plug_link_disconnect();
    if (!done) {
        failures++;
        port->say("ÉCHEC : heure non réglée");
    } else {
        port->say("Prise mise au %s", clock_text(plan_ms()));
    }
    return done;
}

static void record(record_kind_t kind, bool on, bool wanted, int64_t gap_ms)
{
    if (recording) {
        const record_t entry = {.time = plan_ms() / 1000, .gap_ms = gap_ms, .kind = kind,
                                .on = on, .wanted = wanted};
        port->save_record(&entry);
    }
}

// Observation ----------------------------------------------------------------------------

// Secondes jusqu'au prochain changement prévu, strictement après second. Deux plages qui se
// touchent n'en produisent pas.
static int next_change(const slot_t *slots, int count, int second)
{
    int nearest = 2 * DAY_S;
    for (int i = 0; i < count * 2; i++) {
        int edge = (i % 2 ? slots[i / 2].off : slots[i / 2].on) * 60 % DAY_S;
        if (expected(slots, count, edge) ==
            expected(slots, count, (edge + DAY_S - 1) % DAY_S)) {
            continue;
        }
        int left = (edge - second + DAY_S) % DAY_S;
        left = left == 0 ? DAY_S : left;
        nearest = left < nearest ? left : nearest;
    }
    return nearest;
}

static bool near_change(const slot_t *slots, int count, int second, int margin)
{
    int start = (second - margin - 1 + DAY_S) % DAY_S;
    return next_change(slots, count, start) <= 2 * margin + 1;
}

static void check(const slot_t *slots, int count)
{
    sample_t sample;
    if (!take_sample(&sample)) {
        unreachable++;
        port->say("Prise injoignable");
        record(RECORD_UNREACHABLE, false, false, 0);
        return;
    }
    int second = second_of_day(sample.read_ms);
    if (near_change(slots, count, second, IGNORED_S)) {
        port->say("%s relevé ignoré, trop près d'un changement", clock_text(sample.read_ms));
        return;
    }
    bool wanted = expected(slots, count, second);
    checks++;
    failures += sample.on != wanted;
    record(RECORD_STATE, sample.on, wanted,
           sample.unixtime ? sample.unixtime * 1000 - sample.read_ms : INT32_MIN);
    char gap[24] = "inconnue";
    if (sample.unixtime != 0) {
        snprintf(gap, sizeof(gap), "%+" PRId64 " s", sample.unixtime - sample.read_ms / 1000);
    }
    port->say("%s %s, prévu %s : %s (source %s, heure de la prise %s)",
              clock_text(sample.read_ms), sample.on ? "allumée" : "éteinte",
              wanted ? "allumée" : "éteinte", sample.on == wanted ? "OK" : "ÉCHEC",
              sample.source, gap);
}

// Compare la prise à slots jusqu'à end : juste avant et après chaque changement, et tous les
// period entre-temps.
static bool observe(const slot_t *slots, int count, int64_t end, int guard, int period)
{
    while (plan_ms() < end) {
        int64_t now = plan_ms();
        int second = second_of_day(now);
        int64_t next = now + period * 1000LL;
        // On part de guard en arrière pour ne pas manquer le relevé qui suit un changement.
        int left = next_change(slots, count, (second - guard + DAY_S) % DAY_S) - guard;
        int64_t before = now + (left - guard) * 1000LL;
        int64_t after = now + (left + guard) * 1000LL;
        int64_t change = before > now ? before : after;
        next = change < next ? change : next;
        if (next > end) {
            return wait_until(end);
        }
        if (!wait_until(next)) {
            return false;
        }
        check(slots, count);
    }
    return !port->stopped();
}

static bool observe_for(const slot_t *slots, int count, int seconds)
{
    return observe(slots, count, plan_ms() + seconds * 1000LL, GUARD_S, PERIOD_S);
}

static void begin(const char *title)
{
    checks = failures = unreachable = 0;
    port->say("=== %s", title);
}

static void finish(const char *title)
{
    const char *result = port->stopped()      ? "ARRÊTÉ"
                         : failures            ? "ÉCHEC"
                         : checks == 0         ? "NON CONCLUANT"
                         : unreachable         ? "OK, avec des relevés manqués"
                                               : "OK";
    port->say("=== %s : %s. %d relevés, %d échecs, %d sans réponse", title, result, checks,
              failures, unreachable);
}

// Essais automatiques ----------------------------------------------------------------------

// Dix plages, le maximum. On ne regarde que les trois premières.
static void run_exec(int argument)
{
    static const slot_t SLOTS[JOB_MAX / 2] = {
        {AT(10, 1), AT(10, 2)},   {AT(10, 3), AT(10, 4)},   {AT(10, 5), AT(10, 6)},
        {AT(12, 0), AT(12, 30)},  {AT(13, 0), AT(13, 30)},  {AT(14, 0), AT(14, 30)},
        {AT(15, 0), AT(15, 30)},  {AT(16, 0), AT(16, 30)},  {AT(17, 0), AT(17, 30)},
        {AT(23, 30), AT(24, 0)}};
    const char *title = "exec : plusieurs plages, heure donnée par le Metro (EXE-01, EXE-02)";
    begin(title);
    if (prepare(SLOTS, COUNT(SLOTS), 0, 10, 0, 20)) {
        observe_for(SLOTS, COUNT(SLOTS), 6 * 60 + 10);
    }
    finish(title);
}

static void run_replace(int argument)
{
    static const slot_t OLD[] = {{AT(10, 1), AT(10, 3)}, {AT(10, 6), AT(10, 7)}};
    static const slot_t NEW[] = {{AT(10, 4), AT(10, 5)}};
    const char *title = "replace : l'ancienne programmation ne s'exécute plus (EXE-03)";
    begin(title);
    if (prepare(OLD, COUNT(OLD), 0, 9, 0, 0) && prepare(NEW, COUNT(NEW), 0, 10, 0, 20)) {
        observe_for(NEW, COUNT(NEW), 7 * 60);
    }
    finish(title);
}

static void run_midnight(int argument)
{
    static const slot_t TODAY[] = {{AT(23, 58), AT(24, 0)}};
    static const slot_t TOMORROW[] = {{AT(0, 0), AT(0, 2)}};
    static const slot_t BOTH[] = {{AT(23, 58), AT(24, 0)}, {AT(0, 0), AT(0, 2)}};
    const char *title = "midnight : pas de coupure à minuit (PLG-03)";
    begin(title);
    if (prepare(TODAY, COUNT(TODAY), 0, 23, 57, 20) && observe_for(BOTH, COUNT(BOTH), 90)) {
        // Comme le contrôleur : le lendemain part avant minuit et supprime l'extinction de 24:00.
        bool sent = connect() && send_slots(TOMORROW, COUNT(TOMORROW));
        plug_link_disconnect();
        if (sent) {
            port->say("Programmation du lendemain envoyée à %s", clock_text(plan_ms()));
            observe(BOTH, COUNT(BOTH), plan_ms() + 220 * 1000LL, GUARD_S, 5);
        } else {
            failures++;
            port->say("ÉCHEC : envoi du lendemain");
        }
    }
    finish(title);
}

// Trois jours simulés : un seul envoi des tâches, mais l'heure est avancée chaque jour.
static void run_repeat(int argument)
{
    static const slot_t SLOTS[] = {{AT(10, 1), AT(10, 2)}};
    const char *title = "repeat : la même journée trois fois, jours simulés (EXE-03)";
    begin(title);
    bool going = prepare(SLOTS, COUNT(SLOTS), 0, 10, 0, 30);
    for (int day = 0; going && day < 3; day++) {
        going = (day == 0 || jump(day, 10, 0, 30)) && observe_for(SLOTS, COUNT(SLOTS), 120);
    }
    finish(title);
}

// Tâches datées ---------------------------------------------------------------------------

// Paramètres d'une tâche du jour simulé day. id vaut 0 pour une nouvelle tâche.
static void dated_params(char *params, size_t size, int id, int day, int minute, bool on)
{
    struct tm parts = local(port->now_ms());
    parts.tm_mday += day;
    parts.tm_hour = 12;
    parts.tm_isdst = -1;
    mktime(&parts);
    char key[16] = "";
    if (id != 0) {
        snprintf(key, sizeof(key), "\"id\":%d,", id);
    }
    snprintf(params, size,
             "{%s\"enable\":true,\"timespec\":\"0 %d %d %d %d *\",\"calls\":[{\"method\":"
             "\"Switch.Set\",\"params\":{\"id\":0,\"on\":%s}}]}",
             key, minute % 60, minute / 60, parts.tm_mday, parts.tm_mon + 1,
             on ? "true" : "false");
}

// Rend l'identifiant de la tâche dans la prise, ou 0.
static int create_dated(int day, int minute, bool on)
{
    char params[220];
    dated_params(params, sizeof(params), 0, day, minute, on);
    if (call("Schedule.Create", params) != ESP_OK) {
        return 0;
    }
    // Le premier « id » de la réponse est celui de la requête.
    const char *result = strstr(response, "\"result\"");
    const char *id = result ? strstr(result, "\"id\":") : NULL;
    return id ? atoi(id + 5) : 0;
}

static bool update_dated(int id, int day, int minute, bool on)
{
    char params[220];
    dated_params(params, sizeof(params), id, day, minute, on);
    return call("Schedule.Update", params) == ESP_OK;
}

static bool delete_job(int id)
{
    char params[24];
    snprintf(params, sizeof(params), "{\"id\":%d}", id);
    return call("Schedule.Delete", params) == ESP_OK;
}

// Une étape de l'essai, avec la connexion encore ouverte.
static bool step(bool done, const char *what)
{
    plug_link_disconnect();
    port->say("%s : %s", what, done ? "OK" : "ÉCHEC");
    failures += !done;
    return done;
}

static void run_dated(int argument)
{
    static const slot_t SLOTS[] = {{AT(10, 1), AT(10, 2)}};
    const char *title = "dated : une tâche datée du lendemain attend le lendemain";
    begin(title);
    bool going = prepare(NULL, 0, 0, 10, 0, 0);
    if (going) {
        bool created = connect() && create_dated(1, SLOTS[0].on, true) &&
                       create_dated(1, SLOTS[0].off, false);
        going = step(created, "Tâches de demain enregistrées") && jump(0, 10, 0, 30);
    }
    for (int day = 0; going && day < 3; day++) {
        going = (day == 0 || jump(day, 10, 0, 30)) &&
                observe_for(SLOTS, day == 1 ? COUNT(SLOTS) : 0, 120);
    }
    finish(title);
}

// Le lendemain est envoyé puis corrigé pendant une plage d'aujourd'hui, sans tout effacer.
static void run_partial(int argument)
{
    static const slot_t TODAY[] = {{AT(10, 1), AT(10, 5)}};
    static const slot_t TOMORROW[] = {{AT(10, 1), AT(10, 2)}};
    const char *title = "partial : changer demain sans toucher à aujourd'hui";
    int today[2] = {0}, tomorrow[4] = {0};
    begin(title);
    bool going = prepare(NULL, 0, 0, 10, 0, 0);
    if (going) {
        bool created = connect() && (today[0] = create_dated(0, TODAY[0].on, true)) &&
                       (today[1] = create_dated(0, TODAY[0].off, false));
        going = step(created, "Tâches d'aujourd'hui enregistrées") && jump(0, 10, 0, 30) &&
                observe_for(TODAY, COUNT(TODAY), 50);
    }
    if (going) {
        // Demain, deux plages : 10:03-10:04, puis 10:06-10:07.
        bool created = connect() && (tomorrow[0] = create_dated(1, AT(10, 3), true)) &&
                       (tomorrow[1] = create_dated(1, AT(10, 4), false)) &&
                       (tomorrow[2] = create_dated(1, AT(10, 6), true)) &&
                       (tomorrow[3] = create_dated(1, AT(10, 7), false));
        going = step(created, "Demain ajouté, deux plages");
    }
    if (going) {
        // Il n'en reste qu'une, déplacée à 10:01-10:02.
        bool changed = connect() && update_dated(tomorrow[0], 1, TOMORROW[0].on, true) &&
                       update_dated(tomorrow[1], 1, TOMORROW[0].off, false) &&
                       delete_job(tomorrow[2]) && delete_job(tomorrow[3]);
        going = step(changed, "Demain corrigé, une plage") &&
                observe(TODAY, COUNT(TODAY), plan_ms() + 300 * 1000LL, GUARD_S, PERIOD_S);
    }
    if (going) {
        bool deleted = connect() && delete_job(today[0]) && delete_job(today[1]);
        going = step(deleted, "Tâches d'aujourd'hui effacées") && jump(1, 10, 0, 30);
    }
    if (going) {
        observe_for(TOMORROW, COUNT(TOMORROW), 420);
    }
    finish(title);
}

static void clean(void)
{
    shift_ms = 0;
    bool done = connect() && call("Schedule.DeleteAll", NULL) == ESP_OK;
    // On éteint même si l'effacement a échoué.
    done = plug_link_is_connected() && set_switch(false) && done && set_time();
    plug_link_disconnect();
    port->say("Remise au propre (tâches effacées, prise éteinte, à l'heure) : %s",
              done ? "OK" : "ÉCHEC");
}

static void run_clean(int argument)
{
    clean();
}

static void run_quick(int argument)
{
    void (*const SERIES[])(int) = {run_exec, run_replace, run_midnight, run_repeat};
    int failed = 0;
    for (int i = 0; i < COUNT(SERIES) && !port->stopped(); i++) {
        SERIES[i](0);
        failed += failures != 0 || checks == 0;
    }
    clean();
    port->say("=== Série %s, %d essais non réussis", port->stopped() ? "arrêtée" : "terminée",
              failed);
}

// Essais avec un geste ---------------------------------------------------------------------

static void say_state(const char *moment, const sample_t *sample)
{
    port->say("%s : %s, source %s, démarrée depuis %" PRId64 " s, heure %s", moment,
              sample->on ? "ALLUMÉE" : "ÉTEINTE", sample->source, sample->uptime,
              sample->unixtime ? clock_text(sample->unixtime * 1000) : "INCONNUE");
}

static void say_answer(const char *method, const char *params)
{
    if (call(method, params) == ESP_OK) {
        port->say("%s : %.400s", method, response);
    }
}

static void run_outage(int argument)
{
    static const slot_t SLOTS[] = {{AT(10, 1), AT(10, 20)}, {AT(10, 31), AT(10, 32)}};
    const char *title = "outage : coupure de courant";
    sample_t sample = {0};
    begin(title);
    if (!prepare(SLOTS, COUNT(SLOTS), 0, 10, 0, 30) || !observe_for(SLOTS, COUNT(SLOTS), 50) ||
        !take_sample(&sample)) {
        finish(title);
        return;
    }
    say_state("Avant la coupure", &sample);
    port->say(">>> DÉBRANCHER LA PRISE, ATTENDRE 10 S, LA REBRANCHER");
    int64_t before = sample.uptime, limit = plan_ms() + MANUAL_TIMEOUT_S * 1000LL;
    bool restarted = false;
    while (!restarted && plan_ms() < limit && !port->stopped()) {
        restarted = take_sample(&sample) && sample.uptime < before;
        if (!restarted) {
            port->wait_ms(2000);
        }
    }
    if (!restarted) {
        failures++;
        port->say("ÉCHEC : aucun redémarrage vu");
        finish(title);
        return;
    }
    say_state("Après la coupure", &sample);
    if (connect()) {
        say_answer("Switch.GetConfig", "{\"id\":0}");
        say_answer("Schedule.List", NULL);
    }
    plug_link_disconnect();

    // Sans remise à l'heure, on constate seulement.
    bool was_on = sample.on;
    limit = plan_ms() + UNSET_WATCH_S * 1000LL;
    while (plan_ms() < limit && !port->stopped()) {
        if (take_sample(&sample) && sample.on != was_on) {
            say_state("Changement sans remise à l'heure", &sample);
            was_on = sample.on;
        }
        port->wait_ms(5000);
    }
    say_state("Sans remise à l'heure", &sample);

    // Une fois à l'heure, sans nouvel envoi des tâches. La sortie est remise à éteint, comme
    // prévu à cette heure.
    bool off = connect() && set_switch(false);
    plug_link_disconnect();
    if (off && jump(0, 10, 30, 30)) {
        observe_for(SLOTS, COUNT(SLOTS), 120);
    } else if (!off) {
        failures++;
        port->say("ÉCHEC : prise non éteinte");
    }
    finish(title);
}

static void run_button(int argument)
{
    static const slot_t SLOTS[] = {{AT(10, 1), AT(10, 20)}, {AT(10, 31), AT(10, 32)}};
    const char *title = "button : appui sur le bouton pendant une plage";
    sample_t sample = {0};
    begin(title);
    if (!prepare(SLOTS, COUNT(SLOTS), 0, 10, 0, 30) || !observe_for(SLOTS, COUNT(SLOTS), 50)) {
        finish(title);
        return;
    }
    port->say(">>> APPUYER UNE FOIS, BRIÈVEMENT, SUR LE BOUTON DE LA PRISE");
    int64_t limit = plan_ms() + MANUAL_TIMEOUT_S * 1000LL;
    bool pressed = false;
    while (!pressed && plan_ms() < limit && !port->stopped()) {
        pressed = take_sample(&sample) && !sample.on;
        if (!pressed) {
            port->wait_ms(2000);
        }
    }
    if (pressed) {
        say_state("Après l'appui", &sample);
        port->say("Écart d'heure après l'appui : %" PRId64 " s",
                  sample.unixtime - sample.read_ms / 1000);
        // La plage suivante doit s'exécuter normalement, sans nouvel envoi.
        if (jump(0, 10, 30, 30)) {
            observe_for(SLOTS, COUNT(SLOTS), 120);
        }
    } else {
        failures++;
        port->say("ÉCHEC : aucun appui vu");
    }
    finish(title);
}

// Essai long -----------------------------------------------------------------------------

static bool say_gap(int64_t *gap)
{
    int64_t uncertainty;
    bool measured = connect() && measure_gap(gap, &uncertainty);
    plug_link_disconnect();
    if (measured) {
        record(port->clock_is_exact() ? RECORD_EXACT_GAP : RECORD_GAP, false, false, *gap);
        port->say("Écart de l'heure de la prise : %+" PRId64 " ms, à %" PRId64 " ms près", *gap,
                  uncertainty);
    } else {
        port->say("Écart non mesuré");
    }
    return measured;
}

static void run_gap(int argument)
{
    int64_t gap;
    shift_ms = 0;
    say_gap(&gap);
}

static const slot_t LONG_SLOTS[] = {{AT(7, 0), AT(7, 30)},
                                    {AT(12, 0), AT(12, 30)},
                                    {AT(18, 0), AT(19, 0)},
                                    {AT(22, 0), AT(22, 30)}};
static const char *const LONG_TITLE =
    "long : dérive et répétition, sans nouvel envoi (EXE-02, EXE-03, HOR-01)";

// Avec un serveur de temps, la dérive se compte depuis le départ de l'essai. Sinon, elle est
// relative au Metro, et repart de zéro à chacun de ses redémarrages.
static void follow(long_state_t state, int64_t first)
{
    int64_t start = plan_ms();
    while (plan_ms() < state.end_ms) {
        int64_t pause = plan_ms() + LONG_PERIOD_S * 1000LL;
        if (!observe(LONG_SLOTS, COUNT(LONG_SLOTS), pause < state.end_ms ? pause : state.end_ms,
                     LONG_GUARD_S, DAY_S)) {
            break;
        }
        check(LONG_SLOTS, COUNT(LONG_SLOTS));
        int64_t gap;
        if (say_gap(&gap)) {
            bool exact = port->clock_is_exact();
            int64_t elapsed = plan_ms() - (exact ? state.start_ms : start);
            int64_t drift = gap - (exact ? state.first_gap_ms : first);
            port->say("Dérive %s : %+" PRId64 " ms en %" PRId64 " min, soit %+" PRId64
                      " ms par jour",
                      exact ? "exacte" : "relative au Metro", drift, elapsed / 60000,
                      drift * DAY_S * 1000 / elapsed);
        }
    }
    recording = false;
    state.active = false;
    port->save_state(&state);
    finish(LONG_TITLE);
}

// À l'heure réelle, un seul réglage au début.
static void run_long(int hours)
{
    begin(LONG_TITLE);
    struct tm now = local(port->now_ms());
    if (!prepare(LONG_SLOTS, COUNT(LONG_SLOTS), 0, now.tm_hour, now.tm_min, now.tm_sec)) {
        finish(LONG_TITLE);
        return;
    }
    // prepare arrondit à la seconde : on revient à l'heure exacte.
    shift_ms = 0;
    long_state_t state = {.active = true, .address = *target};
    bool ready =
        connect() && set_time() &&
        set_switch(expected(LONG_SLOTS, COUNT(LONG_SLOTS), second_of_day(plan_ms())));
    plug_link_disconnect();
    if (!ready || !say_gap(&state.first_gap_ms)) {
        failures++;
        finish(LONG_TITLE);
        return;
    }
    state.start_ms = plan_ms();
    state.end_ms = state.start_ms + hours * 3600000LL;
    port->save_state(&state);
    recording = true;
    follow(state, state.first_gap_ms);
}

void trial_resume(const long_state_t *state)
{
    begin(LONG_TITLE);
    port->say("Reprise après un redémarrage du Metro");
    shift_ms = 0;
    recording = true;
    // Sans serveur de temps, le Metro a pu perdre l'heure : il reprend celle de la prise.
    sample_t sample = {0};
    int64_t first;
    while (!port->stopped()) {
        if (take_sample(&sample) && sample.unixtime != 0) {
            if (!port->clock_is_exact()) {
                port->set_now(port->now_ms() + sample.unixtime * 1000 - sample.read_ms);
            }
            record(RECORD_RESTART, sample.on, false, 0);
            if (say_gap(&first)) {
                follow(*state, first);
                return;
            }
        }
        for (int i = 0; i < 150 && !port->stopped(); i++) {
            port->wait_ms(200);
        }
    }
    recording = false;
    finish(LONG_TITLE);
}

const trial_t TRIALS[] = {
    {"quick", "exec, replace, midnight, repeat puis clean, environ 25 minutes", run_quick},
    {"exec", "Dix plages, dont trois observées", run_exec},
    {"replace", "Remplacement d'une programmation", run_replace},
    {"midnight", "Enchaînement de deux plages à minuit", run_midnight},
    {"repeat", "La même journée trois fois, en jours simulés", run_repeat},
    {"dated", "Tâche datée du lendemain, 6 minutes", run_dated},
    {"partial", "Lendemain changé tâche par tâche, 13 minutes", run_partial},
    {"outage", "Coupure de courant, avec un geste", run_outage},
    {"button", "Appui sur le bouton, avec un geste", run_button},
    {"long", "long <heures> : dérive, à l'heure réelle", run_long},
    {"gap", "Écart d'heure entre la prise et le Metro", run_gap},
    {"clean", "Efface les tâches, éteint la prise et la met à l'heure", run_clean},
};
const int TRIAL_COUNT = COUNT(TRIALS);

void trial_init(const trial_port_t *new_port, const plug_address_t *new_target)
{
    port = new_port;
    target = new_target;
}
