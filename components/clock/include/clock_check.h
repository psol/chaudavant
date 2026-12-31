// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que vaut l'heure du contrôleur, et ce qu'il faut faire de celle de la prise (HOR-01, AFF-04).
// Fonctions pures. Les cas sont dans specs/design.md, « Heure fournie par un serveur de temps ».

#include <stdbool.h>
#include <stdint.h>

#include "plug_record.h"

#define CLOCK_VERIFIED_DURATION (24 * 3600) // En secondes, AFF-04.
// Relire avant la fin des 24 heures laisse le temps de plusieurs essais si le réseau est en panne.
#define CLOCK_READ_AGE (20 * 3600)
#define CLOCK_RETRY_DELAY 3600 // En secondes, entre deux essais.

// Ce que le contrôleur retient de ses lectures du serveur. Il n'y a pas de compteur d'essais : les dates suffisent.
//
// Contrôleur éteint, la mémoire est perdue. Le firmware enregistre donc `verified_at` et `tried_at` en flash après
// chaque essai, avec le reste de l'état (ticket #19). À chaque réveil :
//
//     clock_record_t record = <relu en flash, ou des zéros>;
//     record.known = controller_clock_start(bus);
//     if (clock_reading_is_due(&record, controller_clock_now())) {
//         server_reading_t reading = controller_clock_read_server();
//         clock_record_reading(&record, reading.result == NETWORK_OK, reading.time);
//         <enregistrer en flash>
//     }
//
// La commande `wifi` de la console lit aussi le serveur : elle demande le même enregistrement.
// Les heures sont en secondes depuis 1970, UTC.
typedef struct {
    bool known;          // Faux si l'horloge a perdu l'heure. Ne s'enregistre pas : l'horloge RTC le dit à chaque réveil.
    int64_t verified_at; // Dernière lecture du serveur, 0 si jamais.
    int64_t tried_at;    // Dernier essai, réussi ou non, 0 si jamais.
} clock_record_t;

// À appeler après chaque essai, avec l'heure du contrôleur, déjà corrigée si le serveur a répondu.
void clock_record_reading(clock_record_t *record, bool answered, int64_t utc);

// Vrai si l'heure a été lue sur le serveur depuis moins de 24 heures. Sinon, l'écran l'indique, et depuis quand :
// `verified_at` (AFF-04, point 4). Si `known` est faux, il n'affiche pas l'heure (point 5).
bool clock_is_verified(const clock_record_t *record, int64_t utc);

// Vrai s'il est temps de lire le serveur. À demander à chaque réveil : aucun réveil n'est ajouté pour cela.
bool clock_reading_is_due(const clock_record_t *record, int64_t utc);

// La réponse du serveur pendant la synchronisation en cours.
typedef enum {
    SERVER_NOT_ASKED,
    SERVER_ANSWERED,
    SERVER_SILENT,
} server_answer_t;

typedef enum {
    PLUG_TIME_KEEP,
    PLUG_TIME_SET,        // Donner à la prise l'heure du contrôleur.
    PLUG_TIME_ASK_SERVER, // Lire le serveur, puis redemander avec sa réponse.
} plug_time_action_t;

typedef enum {
    PLUG_SYNC_ORDINARY,
    PLUG_SYNC_DAILY,       // La prise reçoit l'envoi quotidien : on annule sa dérive.
    PLUG_SYNC_SUMMER_TIME, // Première synchronisation après le passage à l'heure d'été : sans réglage, la
                           // prise manquerait ses tâches, voir specs/hardware.md.
} plug_sync_t;

// `utc` est l'heure du contrôleur au moment où il a lu la prise. Si le serveur a répondu depuis, lui
// ajouter la correction : la durée de la lecture ne compte alors pas comme un écart.
plug_time_action_t plug_time_action(const clock_record_t *record, int64_t utc, const plug_report_t *report,
                                    server_answer_t answer, plug_sync_t sync);
