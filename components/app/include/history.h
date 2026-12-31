// SPDX-License-Identifier: MPL-2.0
#pragma once

// Annuler et rétablir (SAI-04, SAI-12). Fonctions pures.

#include <stdbool.h>
#include <stdint.h>

#include "program.h"

#define HISTORY_SIZE 20 // Nombre à confirmer dans #37.

typedef enum {
    CHANGE_NONE,
    CHANGE_ACTIVE, // Plage choisie ou enlevée pour un jour.
    CHANGE_SPAN,   // Heures d'une plage, pour tous les jours.
} change_kind_t;

// Une action de l'utilisateur sur le programme, telle qu'il l'a faite.
typedef struct {
    change_kind_t kind;
    int8_t slot;
    int8_t day;    // Pour CHANGE_ACTIVE.
    bool active;   // Pour CHANGE_ACTIVE : la plage est devenue active.
    span_t before, after; // Pour CHANGE_SPAN.
} change_t;

typedef struct {
    change_t changes[HISTORY_SIZE]; // De la plus ancienne à la plus récente.
    int count;
    int done; // Les `done` premières sont faites, les suivantes sont annulées.
} history_t;

void history_clear(history_t *history);
// Efface ce qu'on pouvait rétablir. Pleine, la liste perd l'action la plus ancienne.
void history_add(history_t *history, change_t change);

// L'action que l'appui suivant annulera ou rétablira. CHANGE_NONE s'il n'y en a pas.
change_t history_to_undo(const history_t *history);
change_t history_to_redo(const history_t *history);

// Changent le programme et rendent l'action concernée. CHANGE_NONE si rien ne change.
change_t history_undo(history_t *history, program_t *program);
change_t history_redo(history_t *history, program_t *program);
