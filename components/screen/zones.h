// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les zones de l'écran, chacune dans son fichier.

#include "screen.h"

// `center_y` est la hauteur du centre de l'anneau.
void draw_ring(const view_t *view, page_t *page, int center_y);
void draw_center(const view_t *view, page_t *page, int center_y);
void draw_slots_around(const view_t *view, page_t *page, targets_t *targets);
// `center_y` est celle des petits anneaux. Un jour se touche jusqu'à `bottom`.
void draw_week(const view_t *view, page_t *page, targets_t *targets, int center_y, int bottom);
// Après le semainier, dont il recouvre le bas.
void draw_band(const view_t *view, page_t *page, targets_t *targets);
// Les lignes de la feuille, sous le semainier.
void draw_sheet(const view_t *view, page_t *page, targets_t *targets);

// Un mot en gras dans un cadre arrondi, à droite. Il se touche jusqu'au bord de l'écran. Grisé, il ne se touche pas.
typedef struct {
    const char *text;
    int width;       // BUTTON_NARROW ou BUTTON_WIDE : les boutons d'un même genre ont la même taille.
    int middle;      // Milieu du cadre.
    int top, height; // La bande où il se touche.
    bool gray;
    action_t action;
} button_look_t;

void draw_button(page_t *page, targets_t *targets, const button_look_t *look);

// Le jour de la semaine, 0 pour lundi. `day` est l'écart avec aujourd'hui.
int weekday(const view_t *view, int day);
// « Aujourd'hui », « Demain », puis « Vendredi ».
const char *day_name(const view_t *view, int day);
