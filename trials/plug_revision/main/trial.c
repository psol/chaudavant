// SPDX-License-Identifier: MPL-2.0
#include "trial.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Réglages.
#define ATTEMPTS 5
#define RETRY_MS 2000
#define HAND_LIMIT_MS (10 * 60 * 1000)  // Attente d'un geste.
#define KNOWN_WAIT_MS 32000             // L'heure est réglée 20 s avant une minute pleine.
#define UNKNOWN_WAIT_MS 66000           // Sans heure, on attend plus d'une minute.
#define REBOOT_WAIT_MS 8000

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

// Chaque tâche est essayée à chaque minute. Elle écrit sa clé dans la mémoire de la prise (KVS) : cinq
// tâches de la même minute laissent donc cinq traces, sans dépendre de leur ordre.
typedef struct {
    const char *key, *timespec;
} probe_t;
// Les jours un par un : la prise refuse « 1-14,16-31 ».
#define ALL_BUT_9 "1,2,3,4,5,6,7,8,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31"
#define ALL_BUT_15 "1,2,3,4,5,6,7,8,9,10,11,12,13,14,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31"
static const probe_t PROBES[] = {
    {"rv_temoin", "0 * * * * *"},
    {"rv_jours", "0 * * " ALL_BUT_15 " * *"},
    {"rv_annee", "0 * * * * * 2026-2199"},
    {"rv_deux", "0 * * " ALL_BUT_15 " * * 2026-2199"},
    // Exclut le 9, jour où l'horloge interne repart.
    {"rv_sauf9", "0 * * " ALL_BUT_9 " * *"},
    {"rv_debut", "0 * * 1-14 * * 2026-2199"},
    {"rv_fin", "0 * * 16-31 * * 2026-2199"},
    // Tous sauf vendredi : le 15 janvier 2027 est un vendredi.
    {"rv_semaine", "0 * * * * 0,1,2,3,4,6 2026-2199"},
    {"rv_noms", "0 * * * * SUN,MON,TUE,WED,THU,SAT 2026-2199"},
};
#define JOB_MAX 20  // Maximum de la prise.
#define PROBE_COUNT COUNT(PROBES)
// La tâche que le produit utiliserait : elle allume la prise, avec une durée.
#define SWITCH_TIMESPEC "0 * * " ALL_BUT_15 " * * 2026-2199"

// Écritures dont on veut seulement savoir si la prise les accepte.
static const char *const SYNTAXES[] = {
    "0 0 3 1-14,16-31 * *", "0 3 1-14,16-31 * *",   "0 0 3 1-3,5 * *",  "0 0 3 1,3-5 * *",
    "0 0 3 1-14 * *",       "0 0 3 16-31 * *",      "0 0 3 1,2,3 * *",  "0 0 3 " ALL_BUT_15 " * *",
    "0 0 3 1-14/1,16-31/1 * *", "0 0 1-3,5-7 * * *", "0 0 3 * 1-3,5-12 *", "0 0 3 * * MON-WED,FRI-SUN",
    "0 0 3 * * 0,1,2,4,5,6", "0 0 3 * * SUN,MON,TUE,THU,FRI,SAT",
};

static const trial_port_t *port;
static trial_result_t *result;
static const plug_address_t *address;
static char response[8192];
static bool accepted[PROBE_COUNT], switch_accepted;
static bool time_changed;  // La prise a une heure simulée.

// Messages à la prise ---------------------------------------------------------------------

static bool call_quiet(const char *method, const char *params)
{
    return plug_link_call(method, params, response, sizeof(response)) == ESP_OK;
}

static bool call(const char *method, const char *params)
{
    if (!call_quiet(method, params)) {
        port->say("%s : aucune réponse valable", method);
        return false;
    }
    if (strstr(response, "\"error\":{") != NULL) {
        port->say("%s refusé : %.150s", method, response);
        return false;
    }
    return true;
}

static bool open_link(void)
{
    for (int i = 0; i < ATTEMPTS; i++) {
        if (plug_link_connect(address, PLUG_LINK_OPEN) == ESP_OK) {
            return true;
        }
        plug_link_disconnect();
        port->wait_ms(RETRY_MS);
    }
    port->say("Prise injoignable");
    return false;
}

// -1 : champ absent. null donne 0.
static int64_t number(const char *name)
{
    char key[32];
    snprintf(key, sizeof(key), "\"%s\":", name);
    const char *start = strstr(response, "\"result\"");
    const char *field = start ? strstr(start, key) : NULL;
    return field ? atoll(field + strlen(key)) : -1;
}

static void check(bool right, const char *what)
{
    result->checks++;
    result->failures += !right;
    port->say("%s : %s", right ? "OK" : "ÉCART", what);
}

static bool set_time(int64_t unix_s)
{
    char params[48];
    snprintf(params, sizeof(params), "{\"unixtime\":%" PRId64 "}", unix_s);
    time_changed = true;
    return call("Sys.SetTime", params);
}

// Compteur ---------------------------------------------------------------------------------

// Lu aux deux endroits. -1 : lecture impossible.
static int64_t read_rev(void)
{
    if (!call("Schedule.List", NULL)) {
        return -1;
    }
    int64_t listed = number("rev");
    if (!call("Sys.GetStatus", NULL)) {
        return -1;
    }
    int64_t status = number("schedule_rev");
    if (listed != status) {
        char text[100];
        snprintf(text, sizeof(text), "Schedule.List donne %" PRId64 ", Sys.GetStatus %" PRId64, listed,
                 status);
        check(false, text);
    }
    return listed;
}

typedef enum { MUST_GROW, MUST_STAY, JUST_NOTE } expectation_t;

// Compare le compteur à sa valeur précédente, et la remplace.
static void compare_rev(int64_t *rev, expectation_t expected, const char *what)
{
    int64_t now = read_rev();
    char text[160];
    snprintf(text, sizeof(text), "%s, compteur %" PRId64 " puis %" PRId64, what, *rev, now);
    if (expected == JUST_NOTE) {
        port->say("NOTE : %s", text);
    } else {
        check(now >= 0 && *rev >= 0 && (expected == MUST_GROW ? now > *rev : now == *rev), text);
    }
    *rev = now;
}

static int create(const char *timespec, const char *calls)
{
    char params[400];
    snprintf(params, sizeof(params), "{\"enable\":true,\"timespec\":\"%s\",\"calls\":[%s]}", timespec, calls);
    return call("Schedule.Create", params) ? (int)number("id") : 0;
}

#define OFF_CALL "{\"method\":\"Switch.Set\",\"params\":{\"id\":0,\"on\":false}}"

static bool try_changes(int64_t *rev)
{
    char params[200];
    compare_rev(rev, MUST_STAY, "Simple relecture");
    int id = create("0 0 3 * * *", OFF_CALL);
    if (id <= 0) {
        return false;
    }
    compare_rev(rev, MUST_GROW, "Ajout");
    snprintf(params, sizeof(params), "{\"id\":%d,\"timespec\":\"0 5 3 * * *\"}", id);
    call("Schedule.Update", params);
    compare_rev(rev, MUST_GROW, "Modification de l'heure");
    call("Schedule.Update", params);
    compare_rev(rev, JUST_NOTE, "Modification identique");
    snprintf(params, sizeof(params), "{\"id\":%d,\"enable\":false}", id);
    call("Schedule.Update", params);
    compare_rev(rev, MUST_GROW, "Désactivation");
    call_quiet("Schedule.Create", "{\"timespec\":\"0 99 3 * * *\",\"calls\":[" OFF_CALL "]}");
    port->say("Ajout volontairement faux : %.120s", response);
    compare_rev(rev, JUST_NOTE, "Ajout refusé");
    snprintf(params, sizeof(params), "{\"id\":%d}", id);
    call("Schedule.Delete", params);
    compare_rev(rev, MUST_GROW, "Effacement");
    call("Schedule.DeleteAll", NULL);
    compare_rev(rev, JUST_NOTE, "Tout effacer, déjà vide");
    call("Switch.Set", "{\"id\":0,\"on\":true}");
    call("Switch.Set", "{\"id\":0,\"on\":false}");
    compare_rev(rev, MUST_STAY, "Allumage et extinction en Bluetooth");
    call("Sys.SetConfig", "{\"config\":{\"location\":{\"tz\":\"Europe/Paris\"}}}");
    compare_rev(rev, MUST_STAY, "Réglage du fuseau");
    return *rev >= 0;
}

// Gestes ------------------------------------------------------------------------------------

static bool wait_button(void)
{
    int64_t end = port->now_ms() + HAND_LIMIT_MS;
    port->say(">>> Appuyer brièvement sur le bouton de la prise");
    port->show("APPUYER UNE FOIS", "SUR LE BOUTON DE LA PRISE");
    while (port->now_ms() < end) {
        if (!call("Switch.GetStatus", "{\"id\":0}")) {
            return false;
        }
        if (strstr(response, "\"source\":\"button\"") != NULL) {
            return true;
        }
        port->wait_ms(500);
    }
    return false;
}

static int64_t uptime(void)
{
    return call("Sys.GetStatus", NULL) ? number("uptime") : -1;
}

static bool wait_power_cut(void)
{
    int64_t before = uptime(), start = port->now_ms();
    plug_link_disconnect();
    port->say(">>> Débrancher la prise, attendre 5 secondes, la rebrancher");
    port->show("DEBRANCHER LA PRISE", "PUIS LA REBRANCHER APRES 5 S");
    while (before >= 0 && port->now_ms() - start < HAND_LIMIT_MS) {
        port->wait_ms(1000);
        if (plug_link_connect(address, PLUG_LINK_OPEN) == ESP_OK) {
            int64_t now = uptime();
            if (now >= 0 && now < before + (port->now_ms() - start) / 1000 - 3) {
                port->say("Courant revenu, prise démarrée depuis %" PRId64 " s", now);
                return true;
            }
        }
        plug_link_disconnect();
    }
    return false;
}

static void try_syntaxes(void)
{
    for (int i = 0; i < COUNT(SYNTAXES); i++) {
        int id = create(SYNTAXES[i], OFF_CALL);
        port->say("ÉCRITURE « %s » : %s", SYNTAXES[i], id > 0 ? "acceptée" : "REFUSÉE");
        if (id > 0) {
            // Relue telle qu'envoyée ? La prise pourrait la couper.
            check(call("Schedule.List", NULL) && strstr(response, SYNTAXES[i]) != NULL, "Relue à l'identique");
            call("Schedule.DeleteAll", NULL);
        }
    }
}

// Vingt tâches avec la plus longue écriture : la relecture donne la plus longue réponse possible.
static void try_full_schedule(void)
{
    int created = 0, read = 0;
    char timespec[160], text[100];
    for (int i = 0; i < JOB_MAX; i++) {
        snprintf(timespec, sizeof(timespec), "0 %d 23 " ALL_BUT_9 " * * 2026-2199", i);
        created += create(timespec, "{\"method\":\"Switch.Set\",\"params\":"
                                    "{\"id\":0,\"on\":true,\"toggle_after\":86340}}") > 0;
    }
    int64_t start = port->now_ms();
    bool listed = call("Schedule.List", NULL);
    int64_t duration = port->now_ms() - start;
    for (int i = 0; i < JOB_MAX && listed; i++) {
        snprintf(timespec, sizeof(timespec), "\"0 %d 23 " ALL_BUT_9 " * * 2026-2199\"", i);
        read += strstr(response, timespec) != NULL;
    }
    snprintf(text, sizeof(text), "%d tâches créées, %d relues à l'identique, %d octets, %" PRId64 " ms", created,
             read, (int)strlen(response), duration);
    check(created == JOB_MAX && read == JOB_MAX, text);
    call("Schedule.DeleteAll", NULL);
}

// Tâches à la minute --------------------------------------------------------------------------

static bool create_probes(void)
{
    for (int i = 0; i < PROBE_COUNT; i++) {
        char calls[120];
        snprintf(calls, sizeof(calls), "{\"method\":\"KVS.Set\",\"params\":{\"key\":\"%s\",\"value\":\"1\"}}",
                 PROBES[i].key);
        accepted[i] = create(PROBES[i].timespec, calls) > 0;
        port->say("« %s » : %s", PROBES[i].timespec, accepted[i] ? "acceptée" : "REFUSÉE");
    }
    switch_accepted = create(SWITCH_TIMESPEC, "{\"method\":\"Switch.Set\",\"params\":"
                                              "{\"id\":0,\"on\":true,\"toggle_after\":5}}") > 0;
    port->say("Allumage de 5 s, « %s » : %s", SWITCH_TIMESPEC, switch_accepted ? "acceptée" : "REFUSÉE");
    return accepted[0];
}

static bool erase_marks(void)
{
    for (int i = 0; i < PROBE_COUNT; i++) {
        char params[40];
        snprintf(params, sizeof(params), "{\"key\":\"%s\"}", PROBES[i].key);
        if (!call_quiet("KVS.Delete", params)) {  // Une clé absente est une erreur normale.
            return false;
        }
    }
    // L'origine du dernier ordre redevient le Bluetooth.
    return call("Switch.Set", "{\"id\":0,\"on\":false}");
}

// Attend une minute pleine, puis compare les tâches exécutées à celles attendues.
// expected : un caractère par tâche, puis un pour l'allumage. « x » : doit s'exécuter.
static bool observe(const char *name, int64_t unix_s, const char *expected, int64_t *rev)
{
    port->show("ESSAI EN COURS", "PLUS RIEN A FAIRE");
    if (!open_link()) {
        return false;
    }
    int64_t start = port->now_ms();
    if ((unix_s != 0 && !set_time(unix_s)) || !erase_marks()) {
        return false;
    }
    if (unix_s == 0) {
        start = port->now_ms();
    }
    int64_t left = start + (unix_s ? KNOWN_WAIT_MS : UNKNOWN_WAIT_MS) - port->now_ms();
    port->wait_ms(left > 0 ? (int)left : 0);
    if (!plug_link_is_connected() && !open_link()) {
        return false;
    }
    if (!call("Sys.GetStatus", NULL)) {
        return false;
    }
    bool known = number("unixtime") > 0;
    port->say("--- %s : heure %s, démarrée depuis %" PRId64 " s", name, known ? "connue" : "inconnue",
              number("uptime"));
    check(known == (unix_s != 0), unix_s ? "La prise a l'heure" : "La prise n'a pas l'heure");
    if (!call("KVS.GetMany", "{\"match\":\"rv_*\"}")) {
        return false;
    }
    char text[200];
    for (int i = 0; i < PROBE_COUNT; i++) {
        char key[24];
        snprintf(key, sizeof(key), "\"%s\"", PROBES[i].key);
        const char *start_of_result = strstr(response, "\"result\"");
        bool ran = start_of_result && strstr(start_of_result, key) != NULL;
        snprintf(text, sizeof(text), "« %s » %s", PROBES[i].timespec, ran ? "exécutée" : "non exécutée");
        if (accepted[i]) {
            check(ran == (expected[i] == 'x'), text);
        }
        if (i == 0 && !ran) {
            port->say("Sans le témoin, cette observation ne prouve rien");
        }
    }
    if (!call("Switch.GetStatus", "{\"id\":0}")) {
        return false;
    }
    bool ran = strstr(response, "\"source\":\"timer\"") || strstr(response, "\"source\":\"loopback\"");
    snprintf(text, sizeof(text), "Allumage « %s » %s", SWITCH_TIMESPEC, ran ? "exécuté" : "non exécuté");
    if (switch_accepted) {
        check(ran == (expected[PROBE_COUNT] == 'x'), text);
    }
    compare_rev(rev, MUST_STAY, "Après exécution des tâches");
    return true;
}

// Déroulé -----------------------------------------------------------------------------------

// 20 s avant 12:01 à Paris.
#define JAN_14_2027 INT64_C(1799924440)
#define DAY_S INT64_C(86400)
#define DEC_20_2025 INT64_C(1766228440)

// Compteur, bouton et coupure de courant.
static bool run_by_hand(int64_t *rev)
{
    if (!try_changes(rev)) {
        return false;
    }
    if (!wait_button()) {
        port->say("Bouton non vu");
        return false;
    }
    compare_rev(rev, MUST_STAY, "Appui sur le bouton");
    if (!create_probes()) {
        return false;
    }
    *rev = read_rev();
    if (!wait_power_cut()) {
        port->say("Coupure non vue");
        return false;
    }
    compare_rev(rev, MUST_STAY, "Coupure de courant");
    return observe("Heure inconnue après la coupure", 0, "xx--------", rev);
}

static bool run(bool by_hand)
{
    int64_t rev = read_rev();
    if (rev < 0) {
        return false;
    }
    try_syntaxes();
    try_full_schedule();
    rev = read_rev();
    if (by_hand ? !run_by_hand(&rev) : !create_probes()) {
        return false;
    }
    if (!by_hand) {
        rev = read_rev();
    }
    if (!set_time(JAN_14_2027)) {
        return false;
    }
    compare_rev(&rev, MUST_STAY, "Mise à l'heure");
    if (!observe("14 janvier 2027", JAN_14_2027, "xxxxxx-xxx", &rev) ||
        !observe("15 janvier 2027, jour exclu", JAN_14_2027 + DAY_S, "x-x-x-----", &rev) ||
        !observe("16 janvier 2027", JAN_14_2027 + 2 * DAY_S, "xxxxx-xxxx", &rev)) {
        return false;
    }
    if (!call("Shelly.Reboot", NULL)) {
        return false;
    }
    port->wait_ms(REBOOT_WAIT_MS);
    plug_link_disconnect();
    if (!open_link()) {
        return false;
    }
    compare_rev(&rev, MUST_STAY, "Redémarrage demandé");
    if (!observe("Heure inconnue après le redémarrage", 0, "xx--------", &rev)) {
        return false;
    }
    // En dernier : la prise pourrait refuser une heure passée.
    return observe("20 décembre 2025, année exclue", DEC_20_2025, "xx--x-----", &rev);
}

// Efface les tâches et les clés, éteint la prise et lui rend l'heure qu'elle avait, si elle en avait une.
static bool clean(int64_t clock_offset_s)
{
    if (!plug_link_is_connected() && !open_link()) {
        return false;
    }
    bool done = call("Schedule.DeleteAll", NULL);
    done = erase_marks() && done;
    if (clock_offset_s != 0) {
        done = set_time(port->now_ms() / 1000 + clock_offset_s) && done;
    }
    done = done && call("Schedule.List", NULL) && strstr(response, "\"timespec\"") == NULL;
    // Sans vraie heure à rendre, un redémarrage efface l'heure simulée.
    if (clock_offset_s == 0 && time_changed) {
        done = call("Shelly.Reboot", NULL) && done;
    }
    return done;
}

bool trial_run(const trial_port_t *new_port, const plug_address_t *new_address, bool by_hand,
               trial_result_t *new_result)
{
    port = new_port;
    address = new_address;
    result = new_result;
    *result = (trial_result_t){0};
    time_changed = false;
    bool started = open_link() && call("Shelly.GetDeviceInfo", NULL);
    // Seule la prise connue, en 1.8.99, est la cible de cet essai.
    if (started && strstr(response, "\"ver\":\"1.8.99") == NULL) {
        port->say("Ce n'est pas la prise en 1.8.99 : abandon sans y toucher");
        started = false;
    }
    if (!started || !call("Schedule.List", NULL)) {
        plug_link_disconnect();
        return false;
    }
    if (strstr(response, "\"timespec\"") != NULL) {
        port->say("La prise contient déjà des tâches : abandon sans y toucher. %.600s", response);
        plug_link_disconnect();
        return false;
    }
    if (!call("Sys.GetStatus", NULL)) {
        plug_link_disconnect();
        return false;
    }
    int64_t unix_s = number("unixtime");
    int64_t offset = unix_s > 0 ? unix_s - port->now_ms() / 1000 : 0;
    port->say("Prise en 1.8.99, démarrée depuis %" PRId64 " s, heure %s", number("uptime"),
              unix_s > 0 ? "connue" : "inconnue");
    bool complete = run(by_hand);
    bool cleaned = clean(offset);
    check(cleaned, "Remise au propre (tâches et clés effacées, prise éteinte, heure rendue ou oubliée)");
    plug_link_disconnect();
    return complete;
}
