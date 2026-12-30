// SPDX-License-Identifier: MPL-2.0
#pragma once

// Page en noir et blanc, dessinée en entier en mémoire. paint_flush n'envoie à l'écran que ce qui a
// changé depuis le dernier envoi. Les coordonnées suivent le sens choisi pour l'écran.

#include <stdbool.h>
#include <stdint.h>

#include "epd.h"
#include "font.h"

typedef enum { TURN_PORTRAIT, TURN_LANDSCAPE, TURN_PORTRAIT_FLIPPED, TURN_LANDSCAPE_FLIPPED } turn_t;
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } align_t;

bool paint_init(void);
void paint_turn(turn_t turn);
int paint_width(void);
int paint_height(void);
// Passe d'un point de l'écran à un point de la page.
void paint_from_screen(int *x, int *y);

void paint_clear(void);
void paint_fill(epd_rect_t rect, bool black);
void paint_box(epd_rect_t rect, int radius, int thickness);   // Fond blanc, bord noir.
void paint_solid(epd_rect_t rect, int radius);                // Fond noir.
void paint_ring(int center_x, int center_y, int radius, int thickness);
void paint_disc(int center_x, int center_y, int radius, bool black);
// Morceau d'anneau entre deux heures, en minutes sur un tour de 12 h.
void paint_arc(int center_x, int center_y, int inner, int outer, float from, float to, bool black);
void paint_bits(const uint8_t *bits, int width, int height, int x, int y);

// `y` est le haut des majuscules.
int paint_text_width(const font_t *font, const char *text);
void paint_text(const font_t *font, const char *text, int x, int y, align_t align, bool black);
// Texte écrit le long du bas d'un cercle, de gauche à droite. `radius` passe au milieu des majuscules.
// `angle` part du bas du cercle, en radians, positif vers la droite. `scale` réduit la police.
void paint_text_arc(const font_t *font, const char *text, float center_x, float center_y, float radius,
                    float angle, float scale, align_t align, bool black);
// Centré dans la zone.
void paint_label(const font_t *font, const char *text, epd_rect_t rect, bool black);

// Lance le dessin de ce qui a changé, sans attendre la fin. L'écran doit être au repos.
// Rend false si l'écran ne répond plus.
bool paint_flush(void);
// Redessine proprement ce que paint_flush a touché, ou tout l'écran. À appeler quand paint_flush n'a
// plus rien à envoyer.
bool paint_clean(void);
bool paint_clean_all(void);
