// SPDX-License-Identifier: MPL-2.0
#pragma once

// Compare la prise à ce que veut le programme, et cherche la cause d'une différence (EXE-06, EXE-08).
// Fonctions pures : elles ne corrigent rien. Le tableau des causes est dans specs/design.md,
// « Contrôle de la prise ».

#include <stdbool.h>
#include <stdint.h>

#include "plug_record.h"
#include "program.h"

#define PLUG_CLOCK_TOLERANCE 60    // En secondes, la tolérance d'EXE-02.
#define PLUG_SYNC_DELAY_MAX (35 * 60) // En secondes, attente la plus longue d'un envoi normal (AFF-11).

// Causes d'une différence. Plusieurs peuvent s'appliquer.
enum {
    // Prévues.
    PLUG_OUTDATED = 1 << 0, // La journée vient de changer, ou l'utilisateur a changé le programme.
    PLUG_GESTURE = 1 << 1,  // Allumée ou éteinte à la main, contre le programme.
    // Imprévues, de cause connue : le contrôleur termine son travail.
    PLUG_SEND_INTERRUPTED = 1 << 2,
    PLUG_LATE = 1 << 3,     // Contrôleur déchargé ou prise hors de portée : le dernier envoi est périmé.
    PLUG_POWER_CUT = 1 << 4,
    PLUG_CLOCK_CONFLICT = 1 << 5,
    PLUG_SUMMER_TIME = 1 << 6, // Plages manquées après le passage à l'heure d'été.
    // Sans cause connue : l'écran signale un problème.
    PLUG_SCHEDULE_CHANGED = 1 << 7,  // Quelqu'un d'autre a modifié la prise.
    PLUG_SCHEDULE_MISTAKEN = 1 << 8, // La prise n'a pas changé : le contrôleur se trompe sur ce qu'il attend.
    PLUG_STATE_UNKNOWN = 1 << 9,
};

// Suite à donner (EXE-08). Une prise qui ne répond pas n'a pas de rapport à comparer.
typedef enum {
    PLUG_IN_SYNC,
    PLUG_ACCEPTED,    // Commandée à la main : on ne corrige pas.
    PLUG_TO_CORRECT,
    PLUG_UNEXPLAINED, // Au moins une différence est sans cause connue.
} plug_result_t;

// Causes des différences à cet instant, 0 si tout est conforme. Le programme doit être à la date du
// jour (program_set_today).
unsigned plug_check(const program_t *program, const plug_record_t *record, int64_t utc,
                    const plug_report_t *report);
plug_result_t plug_result(unsigned causes);

// Vrai pour une différence imprévue, corrigée ou non (JRN-02).
bool plug_is_incident(unsigned causes);
