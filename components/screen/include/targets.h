// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les zones à toucher d'une image, et l'action de chacune. La liste est une copie, sans adresse : la boucle principale
// garde celle de l'écran affiché pendant que le suivant se dessine. Un appui se lit ainsi sur l'écran que
// l'utilisateur voyait.

#include <stdbool.h>

#include "action.h"
#include "paint.h"

#define TARGET_MAX 24

typedef struct {
    bool is_sector; // La zone est `sector` autour de `center`, et non `rect`.
    rect_t rect;
    point_t center;
    sector_t sector;
    action_t action;
} target_t;

typedef struct {
    int count;
    target_t targets[TARGET_MAX];
} targets_t;

void targets_add_rect(targets_t *targets, rect_t rect, action_t action);
void targets_add_sector(targets_t *targets, point_t center, sector_t sector, action_t action);

// L'action du point touché. On peut toucher un peu à côté : la zone la plus proche gagne, ou la dernière ajoutée si
// elles sont à la même distance. ACTION_ELSEWHERE s'il n'y en a pas.
action_t screen_action_at(const targets_t *targets, int x, int y);
