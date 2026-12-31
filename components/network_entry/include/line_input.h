// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une ligne saisie au clavier, caractère par caractère. Fonctions pures.

#include <stdbool.h>
#include <stddef.h>

typedef enum { LINE_READING, LINE_DONE, LINE_TOO_LONG, LINE_CANCELLED } line_state_t;

typedef struct {
    char *text; // Toujours terminé par un zéro.
    size_t size, length;
    bool hidden; // N'afficher aucun caractère, pas même leur nombre (SEC-03).
    bool too_long;
    enum { ESCAPE_NONE, ESCAPE_START, ESCAPE_SEQUENCE } escape;
} line_input_t;

void line_input_start(line_input_t *input, char *text, size_t size, bool hidden);

// Entrée termine la ligne, Ctrl+C l'annule. `echo` reçoit le texte à afficher en réponse, peut-être vide.
line_state_t line_input_add(line_input_t *input, char character, char echo[4]);
