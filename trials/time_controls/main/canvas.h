// SPDX-License-Identifier: MPL-2.0
#pragma once

// Image de l'écran en noir et blanc, en mémoire. On dessine ici, puis on envoie une zone.

#include <stdbool.h>

#include "epd.h"

void canvas_fill(epd_rect_t rect, bool black);
void canvas_frame(epd_rect_t rect, int thickness);
void canvas_invert(epd_rect_t rect);
void canvas_ring(int center_x, int center_y, int radius, int thickness);

// Garde en mémoire un disque de l'image, puis le repose ailleurs. Bien plus rapide que de
// redessiner ses cercles et ses chiffres.
#define CANVAS_DISC_RADIUS 234
void canvas_keep_disc(int center_x, int center_y);
void canvas_paste_disc(int center_x, int center_y);

// Inverse un douzième d'anneau, compté depuis le haut. Rend la zone touchée, prête à envoyer.
epd_rect_t canvas_invert_sector(int center_x, int center_y, int inner, int outer, int sector);

// Flèche qui tourne dans le sens des aiguilles.
void canvas_turn_arrow(int center_x, int center_y, int radius);

// Accepte aussi « : », absent de la police.
void canvas_text(const char *text, int x, int y, int scale);
int canvas_text_width(const char *text, int scale);

// Envoie une zone et lance son dessin, sans attendre la fin. x et w sont élargis à 4 pixels.
bool canvas_show(epd_rect_t rect, epd_mode_t mode);
