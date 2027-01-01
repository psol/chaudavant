// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les zones de l'écran, chacune dans son fichier.

#include "screen.h"

void draw_ring(const view_t *view, page_t *page);
void draw_center(const view_t *view, page_t *page);
void draw_slots_around(const view_t *view, page_t *page, targets_t *targets);
void draw_week(const view_t *view, page_t *page, targets_t *targets);
// Après le semainier, dont il recouvre le bas.
void draw_band(const view_t *view, page_t *page, targets_t *targets);

// Le jour de la semaine, 0 pour lundi. `day` est l'écart avec aujourd'hui.
int weekday(const view_t *view, int day);
