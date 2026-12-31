// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une plage et le réglage de ses heures. Fonctions pures.
// Une heure est un nombre de minutes depuis 0:00, de 0 à DAY_END, en heure locale.

#include <stdbool.h>
#include <stdint.h>

#define DAY_END 1440      // 24:00
#define SLOT_STEP 5       // Pas de réglage d'une heure (PLG-01).
#define SLOT_MIN 15       // Durée minimale d'une plage (SAI-08).
#define SLOT_NAME_SIZE 32 // En octets UTF-8, zéro final compris. La longueur lisible reste à fixer.

typedef struct {
    int16_t start, end;
} span_t;

typedef struct {
    char name[SLOT_NAME_SIZE];
    span_t span;
} slot_t;

// Vrai si une plage peut avoir ces heures (PLG-01).
bool span_is_valid(span_t span);

// Corrigent les heures pendant un réglage (SAI-07) : le résultat est toujours une plage permise.
// `initial` donne les heures au début du réglage, pas celles du pas précédent : l'autre heure peut
// ainsi reprendre sa place.
span_t span_with_start(span_t initial, int start);
span_t span_with_end(span_t initial, int end);
