// SPDX-License-Identifier: MPL-2.0
#pragma once

// Prise simulée : une Shelly Plug M Gen3 en firmware 1.8.99, d'après les constats de
// specs/hardware.md. Elle garde ses tâches, son heure, sa sortie et l'origine du dernier ordre, et répond
// aux mêmes messages JSON-RPC que la vraie, avec le même texte.
//
//     sim_plug_t plug;
//     sim_plug_init(&plug, &clock);
//     sim_plug_connect(&plug);
//     sim_plug_call(&plug, "{\"id\":1,\"src\":\"test\",\"method\":\"Switch.Set\","
//                          "\"params\":{\"id\":0,\"on\":true}}", response, sizeof(response));
//     sim_clock_advance(&clock, 5 * SIM_MINUTE_MS);
//     TEST_ASSERT_TRUE(sim_plug_is_on(&plug));
//
// La prise suit l'horloge du test. On peut avancer de 30 jours d'un coup : chaque tâche s'exécute à son
// heure, et sim_plug_change() rend tous les changements de la sortie.
//
// Un constat manquant est une supposition, signalée « supposé » dans sim_plug.c. Une méthode ou une
// option qui n'est pas simulée est refusée, avec un message sur la sortie d'erreur.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sim_clock.h"

#define SIM_PLUG_JOBS 20
#define SIM_PLUG_CHANGES 2048
#define SIM_PLUG_SOURCE_SIZE 12
#define SIM_PLUG_CALLS_SIZE 512
#define SIM_PLUG_TIMESPEC_SIZE 160  // Une tâche limitée à 30 jours, écrits un par un, tient.
#define SIM_PLUG_KEYS 50
#define SIM_PLUG_KEY_SIZE 43
#define SIM_PLUG_VALUE_SIZE 256

// Durées mesurées, à mettre dans connect_ms et call_ms si la lenteur compte.
#define SIM_PLUG_REAL_CONNECT_MS 600
#define SIM_PLUG_REAL_CALL_MS 700

// Dérive mesurée. La valeur au départ.
#define SIM_PLUG_REAL_DRIFT_MS 2800

typedef struct {
    int64_t at_ms;  // Heure Unix du test, pas celle de la prise.
    bool on;
    char source[SIM_PLUG_SOURCE_SIZE];  // init, GATTS, loopback, button ou timer.
} sim_plug_change_t;

typedef struct {
    int id;  // 0 : place libre.
    bool enable;
    char timespec[SIM_PLUG_TIMESPEC_SIZE];
    char calls[SIM_PLUG_CALLS_SIZE];
    // Un bit par valeur permise.
    uint64_t seconds, minutes;
    uint32_t hours, days, months, weekdays;
    int first_year, last_year;
} sim_plug_job_t;

// Mémoire de la prise (KVS), pour les essais où une tâche laisse une trace. La valeur est du JSON.
typedef struct {
    char key[SIM_PLUG_KEY_SIZE];  // Vide : place libre.
    char value[SIM_PLUG_VALUE_SIZE];
} sim_plug_value_t;

typedef enum {
    SIM_PLUG_ANSWERED,   // La réponse est lue. Elle peut contenir une erreur de la prise.
    SIM_PLUG_NO_LINK,    // Pas de connexion : rien n'est parti.
    SIM_PLUG_NO_ANSWER,  // La liaison a coupé. On ne sait pas si l'ordre est exécuté.
} sim_plug_result_t;

typedef enum {
    SIM_PLUG_LOSE_REQUEST,  // La prise n'a rien reçu.
    SIM_PLUG_LOSE_ANSWER,   // La prise a exécuté l'ordre, mais sa réponse est perdue.
} sim_plug_loss_t;

// Réglable à tout moment par le test : connect_ms, call_ms, load_watts. Le reste passe par les fonctions.
typedef struct {
    sim_clock_t *clock;
    int connect_ms, call_ms;  // Durée d'une connexion et d'un message. 0 au départ.
    double load_watts;        // Puissance de l'appareil quand la sortie est allumée.

    bool powered, reachable, linked;
    int calls_before_cut;     // -1 : pas de coupure prévue.
    sim_plug_loss_t loss;
    int connection_count, call_count;

    bool on;
    char source[SIM_PLUG_SOURCE_SIZE];
    char tag[24];
    int64_t timer_end_us, timer_started_s;  // timer_end_us vaut 0 sans durée en cours.
    double timer_s;

    // Horloge de la prise : à anchor_us du test, elle marquait anchor_ms.
    bool time_known;
    int64_t anchor_us, anchor_ms;
    int64_t set_ms;           // Heure reçue au dernier réglage, ou au démarrage.
    double drift_ms_per_day;
    int64_t checked_s;        // Dernière seconde dont les tâches sont exécutées, à l'heure de la prise.
    int64_t boot_us, reboot_us;
    bool paris;               // Fuseau Europe/Paris. Sinon, UTC.

    sim_plug_job_t jobs[SIM_PLUG_JOBS];
    sim_plug_value_t values[SIM_PLUG_KEYS];
    int schedule_rev, cfg_rev, kvs_rev;
    bool ap_enabled, sta_enabled;

    sim_plug_change_t changes[SIM_PLUG_CHANGES];
    int change_count;
} sim_plug_t;

// Une prise neuve, qui vient d'être branchée : sans heure, sans tâche, éteinte, point d'accès ouvert.
void sim_plug_init(sim_plug_t *plug, sim_clock_t *clock);

// Bluetooth ---------------------------------------------------------------------------------

bool sim_plug_connect(sim_plug_t *plug);
void sim_plug_disconnect(sim_plug_t *plug);
bool sim_plug_is_connected(sim_plug_t *plug);

// request est le message complet, avec "id" et "method".
sim_plug_result_t sim_plug_call(sim_plug_t *plug, const char *request, char *response, size_t size);

// Pannes ------------------------------------------------------------------------------------

void sim_plug_set_reachable(sim_plug_t *plug, bool reachable);  // Hors de portée, ou de nouveau à portée.
// Laisse passer `calls` messages, puis coupe la liaison pendant le suivant. On peut se reconnecter.
void sim_plug_cut_link_after(sim_plug_t *plug, int calls, sim_plug_loss_t loss);
void sim_plug_cut_power(sim_plug_t *plug);
void sim_plug_restore_power(sim_plug_t *plug);
void sim_plug_press_button(sim_plug_t *plug);
void sim_plug_set_drift(sim_plug_t *plug, double ms_per_day);  // Positif : la prise avance.

// Ce que fait vraiment la prise, sans passer par le Bluetooth ----------------------------------

bool sim_plug_is_on(sim_plug_t *plug);
const char *sim_plug_source(sim_plug_t *plug);
int sim_plug_job_count(const sim_plug_t *plug);
bool sim_plug_knows_time(const sim_plug_t *plug);
int64_t sim_plug_ms(sim_plug_t *plug);  // Heure Unix de la prise, même si elle ne la connaît pas.

// Changements de la sortie, du plus ancien au plus récent. Un ordre sans effet n'en fait pas partie.
int sim_plug_change_count(sim_plug_t *plug);
sim_plug_change_t sim_plug_change(sim_plug_t *plug, int index);
void sim_plug_clear_changes(sim_plug_t *plug);

// Vrai si la sortie est éteinte, ou s'éteindra seule avant `hours` heures, sans aucune aide du contrôleur.
bool sim_plug_goes_off_within(sim_plug_t *plug, int hours);
