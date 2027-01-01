// SPDX-License-Identifier: MPL-2.0
#pragma once

// La place des plages dans une demi-journée de l'anneau : celles qui se chevauchent se partagent l'épaisseur.
// Fonction pure.

#include <stdbool.h>

#include "program.h"

#define HALF_DAY (DAY_END / 2)

// La partie d'une plage qui tombe dans la demi-journée.
typedef struct {
    int slot;
    span_t span;  // En minutes depuis le début de la demi-journée.
    bool crosses; // La plage passe midi.
    int lane;     // Son couloir, 0 contre le trait.
    int lanes;    // Nombre de couloirs là où elle se trouve.
} part_t;

// Rend le nombre de parties, dans l'ordre donné. Une plage de l'autre demi-journée n'y est pas.
int find_parts(const program_t *program, const int order[SLOT_MAX], bool afternoon, part_t parts[SLOT_MAX]);
