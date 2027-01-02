// SPDX-License-Identifier: MPL-2.0
#pragma once

// Outils de dessin en noir et blanc, dans une page en mémoire. Sans matériel, et sans rien savoir de ce qu'on dessine.
// Ce qui dépasse de la page est coupé.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "font.h"

// Un bit par pixel, 1 pour le noir. Chaque ligne est complétée à l'octet.
typedef struct {
    int width, height;
    uint8_t *bits; // PAGE_BYTES(width, height) octets, fournis par l'appelant.
} page_t;

#define PAGE_BYTES(width, height) ((size_t)(((width) + 7) / 8) * (height))

typedef struct {
    int x, y, w, h;
} rect_t;

typedef struct {
    float x, y;
} point_t;

typedef enum {
    PAINT_WHITE,
    PAINT_BLACK,
    PAINT_DOTS, // Un gris fait de points noirs sur fond blanc, pour le mode rapide de l'écran. Ils suivent une grille fixe de
                // la page : deux zones voisines se raccordent.
} ink_t;

#define PAINT_DOTS_STEP 4 // Le pas de cette grille.

typedef enum {
    ALIGN_LEFT,
    ALIGN_CENTER,
    ALIGN_RIGHT,
} align_t;

void paint_clear(page_t *page);
bool paint_is_black(const page_t *page, int x, int y); // Faux hors de la page.

// Formes -------------------------------------------------------------------------------------------

void paint_rect(page_t *page, rect_t rect, ink_t ink);
// Coins arrondis.
void paint_rounded(page_t *page, rect_t rect, int radius, ink_t ink);
// Bord noir, intérieur blanc.
void paint_box(page_t *page, rect_t rect, int radius, int thickness);

// Les angles sont en radians, depuis le haut et dans le sens des aiguilles d'une montre. Un secteur va de `from` à `to`,
// avec from <= to. Il peut dépasser un tour ou commencer avant 0.
typedef struct {
    float inner, outer; // Rayons.
    float from, to;
} sector_t;

void paint_sector(page_t *page, point_t center, sector_t sector, ink_t ink);
// Cercle complet. `radius` va jusqu'au bord extérieur du trait.
void paint_ring(page_t *page, point_t center, float radius, float thickness);

// Grise ce qui est déjà dessiné : un pixel sur deux devient blanc, en damier.
void paint_fade(page_t *page, rect_t rect);

// Une image d'un bit par pixel, chaque ligne complétée à l'octet. Seuls ses points noirs se dessinent.
void paint_image(page_t *page, const uint8_t *bits, int width, int height, int x, int y);

// Textes -------------------------------------------------------------------------------------------

// En UTF-8. Un caractère absent de la police ne se dessine pas et ne prend pas de place, voir font_has().
int paint_text_width(const font_t *font, const char *text);
// `y` est le haut des majuscules.
void paint_text(page_t *page, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink);

// Un texte qui suit un cercle et se lit de gauche à droite.
typedef struct {
    point_t center;
    float radius; // Jusqu'au milieu des majuscules.
    float angle;  // Comme pour un secteur. C'est le début, le milieu ou la fin du texte, selon l'alignement.
    bool below;   // Le texte a la tête vers le centre, pour se lire sous le cercle. Sinon, il a le pied vers le centre.
    float scale;  // Réduit la police.
} arc_line_t;

void paint_text_arc(page_t *page, const font_t *font, const char *text, arc_line_t line, align_t align, ink_t ink);
// La largeur du texte sur ce cercle, en radians.
float paint_text_arc_angle(const font_t *font, const char *text, arc_line_t line);
