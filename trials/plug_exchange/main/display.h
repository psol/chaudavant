// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'écran de l'essai : celui du M5Paper, ou rien sur le Metro.

#include <stdbool.h>

#include "main_loop.h"
#include "paint.h"
#include "view.h"

// Compare la mémoire interne et la mémoire externe pour dessiner cette vue et chercher ce qui a changé.
void display_measure(const view_t *view);
// Après main_loop_init() : le toucher et la molette déposent des actions.
bool display_start(void);
void display_show(const page_t *page, show_t what);
void display_write_journal(const journal_event_t *event);
