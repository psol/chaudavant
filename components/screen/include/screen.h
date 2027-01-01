// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'écran du jour. Il se dessine en entier en mémoire, à partir de la vue, selon specs/screen_design.md. Sans matériel,
// et sans règle du produit : ce que montre l'écran est décidé dans app_view().
//
//     screen_draw(&view, &page, &targets);
//     ... l'image est affichée, puis l'utilisateur touche un point ...
//     action = screen_action_at(&targets, x, y);

#include "paint.h"
#include "targets.h"
#include "view.h"

#define SCREEN_WIDTH 540
#define SCREEN_HEIGHT 960

// `page` mesure SCREEN_WIDTH sur SCREEN_HEIGHT. `targets` reçoit les zones à toucher de cette image.
void screen_draw(const view_t *view, page_t *page, targets_t *targets);

// Faux si ce nom de plage est trop large pour sa place, ou contient un caractère que la police n'a pas. À vérifier à la
// saisie. La limite est la même quel que soit le nombre de plages : en ajouter une ne rend jamais un nom trop long.
bool screen_name_fits(const char *name);
