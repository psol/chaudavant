// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le traitement de la boucle principale, sans FreeRTOS : les tests le font tourner sur l'hôte.

#include "dial.h"
#include "journal_note.h"
#include "main_loop.h"
#include "screen.h"

#define OWN_EVENTS_MAX 4

typedef struct {
    const main_loop_functions_t *functions;
    app_state_t state;
    bool sleep; // La dernière action demande de dormir,
    int sleep_seconds; // jusqu'au prochain réveil.
    // L'écran.
    page_t page;
    bool drawing, has_drawn;
    view_t drawn;                // La dernière vue dessinée.
    targets_t displayed, coming; // Les zones de l'écran affiché, et celles de l'image en cours de dessin.
    dial_t dial;                 // Le cadran, tant que l'état dit qu'il est ouvert.
    // Le journal. Ce que note la boucle elle-même attend ici la fin du dessin. Au-delà, c'est la même erreur qui se répète.
    journal_event_t own_events[OWN_EVENTS_MAX];
    int own_count;
    journal_note_t note; // Trop grand pour la pile.
} loop_t;

// `bits` mesure PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT).
void loop_init(loop_t *loop, const main_loop_functions_t *functions, uint8_t *bits);
void loop_start(loop_t *loop, const main_loop_start_t *start);

// Un tour : les actions reçues, une échéance s'il y en a une, le dessin, le journal, puis le sommeil.
void loop_turn(loop_t *loop);

// Combien de temps attendre la prochaine action, en millisecondes.
int64_t loop_wait_ms(const loop_t *loop);
