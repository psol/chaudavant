// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le programme géré par le contrôleur : les plages, et celles qui sont actives chacun des sept jours.
// Fonctions pures. C'est ce que l'utilisateur choisit, et ce qu'on enregistre.

#include <stdbool.h>
#include <stdint.h>

#include "slots.h"

#define DAY_COUNT 7 // Nombre de jours du programme, aujourd'hui compris.
#define SLOT_MAX 5  // Nombre de plages au plus (PLG-06),
#define SLOT_COUNT_MIN 2 // et au moins (PLG-07).

// Les plages actives d'un jour : le bit 0 pour la plage slots[0], le bit 1 pour slots[1], etc.
typedef uint8_t slot_set_t;
_Static_assert(SLOT_MAX <= 8 * sizeof(slot_set_t), "slot_set_t a besoin d'un bit par plage");

// Les plages sont définies une seule fois, pour tous les jours. Chaque jour dit seulement lesquelles sont
// actives. Partout, une plage est désignée par sa place dans `slots`, et un jour par son écart avec
// aujourd'hui : 0 pour aujourd'hui, 1 pour demain, jusqu'à DAY_COUNT - 1.
typedef struct {
    int32_t today; // Date d'aujourd'hui, en jours depuis le 1er janvier 1970. Le 2 janvier 1970 est 1.
    int count;     // Nombre de plages définies.
    slot_t slots[SLOT_MAX]; // Dans l'ordre de création.
    slot_set_t active[DAY_COUNT]; // active[0] pour aujourd'hui, active[1] pour demain, etc.
} program_t;

typedef enum {
    SLOT_OK,
    SLOT_REFUSED_FULL,    // Il y a déjà SLOT_MAX plages.
    SLOT_REFUSED_FEW,     // Il ne reste que SLOT_COUNT_MIN plages : on ne peut pas en retirer.
    SLOT_REFUSED_NAME,    // Nom vide ou trop long.
    SLOT_REFUSED_WIDE,    // L'écran ne peut pas montrer ce nom. Rendu par la fonction de transition.
    SLOT_REFUSED_TAKEN,   // Une autre plage porte déjà ce nom.
    SLOT_REFUSED_SPAN,    // Heures contraires à PLG-01 ou à SAI-08.
    SLOT_REFUSED_UNKNOWN, // Cette plage ou ce jour n'existe pas.
    SLOT_REFUSED_BUSY,    // Pas de mode technique, ou un échange en cours. Rendu par la fonction de transition.
} slot_result_t;

// Le programme d'un contrôleur neuf : trois plages d'exemple, dont une active chaque jour (PLG-07). Sa date est inconnue.
program_t program_new(void);

// Changements (PLG-04, PLG-06, PLG-07). En cas de refus, rien ne change.
slot_result_t slot_add(program_t *program, const char *name, span_t span);
slot_result_t slot_rename(program_t *program, int slot, const char *name);
slot_result_t slot_set_span(program_t *program, int slot, span_t span);
// Les plages créées ensuite avancent d'une place.
slot_result_t slot_remove(program_t *program, int slot);
slot_result_t slot_set_active(program_t *program, int slot, int day, bool active);

// Faux si cette plage ou ce jour n'existe pas.
bool slot_is_active(const program_t *program, int slot, int day);

// Vrai pour les mêmes plages et les mêmes choix. La date ne compte pas.
bool program_equal(const program_t *a, const program_t *b);

// Place des plages dans l'ordre du temps (AFF-09) : par début, puis par fin, puis par création.
void slot_order(const program_t *program, int order[SLOT_MAX]);

// Fait passer le programme à cette date : demain devient aujourd'hui. Les plages restent
// définies, mais aucune n'est activée pour les jours ajoutés à la fin.
// Si l'horloge est corrigée en arrière autour de minuit, rien ne change : on attend qu'elle rattrape
// la date. Si elle recule de plus d'un jour, la date était fausse : les choix restent, à partir du
// nouvel aujourd'hui. Ils restent aussi si la date était encore inconnue, c'est-à-dire 0.
void program_set_today(program_t *program, int32_t today);

// L'union des plages actives d'un jour (PLG-02) : quand la prise doit être allumée. Elle est calculée à la
// demande et jamais enregistrée. Les intervalles sont dans l'ordre du temps et ne se touchent pas.
typedef struct {
    int count;
    span_t spans[SLOT_MAX];
} day_union_t;

day_union_t day_union(const program_t *program, int day);

// Vrai si la prise doit être allumée à cette seconde de la journée. La fin est exclue.
bool union_is_on(const day_union_t *day, int second);
