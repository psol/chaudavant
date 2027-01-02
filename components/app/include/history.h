// SPDX-License-Identifier: MPL-2.0
#pragma once

// Annuler et rétablir (SAI-04, SAI-12). Fonctions pures.

#include <stdbool.h>
#include <stdint.h>

#include "program.h"

#define HISTORY_SIZE 20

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
    uint32_t number; // Donné par history_add(). Il dit quelle action l'écran nommait au moment d'un appui.
} change_t;

typedef struct {
    change_t changes[HISTORY_SIZE]; // De la plus ancienne à la plus récente.
    int count;
    int done; // Les `done` premières sont faites, les suivantes sont annulées.
    uint32_t last_number; // Jamais remis à zéro, même quand la liste se vide : un numéro ne sert qu'une fois.
} history_t;

void history_clear(history_t *history);
// Efface ce qu'on pouvait rétablir. Pleine, la liste perd l'action la plus ancienne.
void history_add(history_t *history, change_t change);

// L'action que l'appui suivant annulera ou rétablira. CHANGE_NONE s'il n'y en a pas.
change_t history_to_undo(const history_t *history);
change_t history_to_redo(const history_t *history);

// Font l'action de ce numéro, si c'est bien la suivante : l'écran nommait peut-être une autre action au moment de l'appui.
// Changent le programme et rendent l'action concernée. CHANGE_NONE si rien ne change.
change_t history_undo(history_t *history, uint32_t number, program_t *program);
change_t history_redo(history_t *history, uint32_t number, program_t *program);
