// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que la prise annonce, et ce que le contrôleur retient d'elle. Le programme, lui, contient les choix de
// l'utilisateur : la prise peut avoir reçu autre chose (EXE-06). Fonctions pures.

#include <stdbool.h>
#include <stdint.h>

#include "program.h"
#include "schedule.h"

// Origine du dernier ordre reçu par la sortie, voir specs/hardware.md.
typedef enum {
    PLUG_SOURCE_INIT,      // Aucun ordre depuis le démarrage de la prise.
    PLUG_SOURCE_BLUETOOTH, // Le contrôleur.
    PLUG_SOURCE_TASK,
    PLUG_SOURCE_BUTTON,
    PLUG_SOURCE_TIMER,     // La fin d'une durée.
    PLUG_SOURCE_OTHER,     // Ni l'un ni l'autre : par exemple un ordre reçu par le WiFi.
} plug_source_t;

// Ce que la prise annonce. Une tâche que le contrôleur n'a pas pu écrire, par exemple désactivée ou
// prévue d'autres années, ne se représente pas dans `schedule` : on met alors `foreign_tasks`.
typedef struct {
    schedule_t schedule;
    bool foreign_tasks;
    int32_t revision; // Compteur de modifications de la programmation.
    bool on;
    plug_source_t source;
    bool has_time;    // Faux après une coupure de courant.
    int64_t time;     // Secondes depuis 1970, UTC.
    int32_t seconds_left; // Allumée pour une durée : secondes avant que la prise s'éteigne seule. Sinon 0.
} plug_report_t;

// À enregistrer en flash, à part du programme.
typedef struct {
    bool sending;         // Un envoi est commencé et pas fini.
    // Le dernier envoi confirmé par une relecture.
    bool confirmed;       // Faux si cette prise n'en a jamais reçu.
    int32_t date;         // Date de la journée envoyée, comme `today` dans le programme.
    schedule_t schedule;  // Sa programmation.
    int32_t revision;     // Compteur de la prise après l'envoi.
    int64_t useful_until; // Fin de cette journée. Ensuite, la prise doit recevoir la suivante.
    // Les gestes de l'utilisateur (AFF-15).
    bool manual_order;    // Le dernier ordre du contrôleur à la sortie était une commande manuelle.
    int64_t off_until;    // Éteinte à la main : fin de l'allumage prévu à ce moment-là, sinon 0.
    int64_t time_set_at;  // Dernier réglage de l'heure de la prise, 0 si jamais (HOR-02).
} plug_record_t;

// Vrai si la sortie est dans cet état à cause d'un geste, au bouton ou sur le contrôleur.
bool plug_is_by_hand(const plug_record_t *record, plug_source_t source);

// La même chose, même si une coupure de courant a effacé dans la prise la trace d'une extinction à la main. À ne demander
// que si la sortie contredit le programme.
bool plug_is_explained_by_hand(const plug_record_t *record, int64_t utc, const plug_report_t *report);

// À appeler quand la relecture confirme l'envoi de la journée `day` du programme.
void plug_record_sent(plug_record_t *record, const program_t *program, int day, int32_t revision);

// À appeler après chaque comparaison. Retient une extinction à la main, car une coupure de courant en
// efface la trace dans la prise.
void plug_record_gesture(plug_record_t *record, const program_t *program, int64_t utc,
                         const plug_report_t *report);
