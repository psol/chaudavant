// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les polices, préparées par make_fonts.py : un bit par pixel, chaque ligne complétée à l'octet.

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint16_t code; // Unicode.
    uint32_t offset;
    uint8_t width, height;
    int8_t left, top; // Depuis le coin du texte.
    uint8_t advance;
} glyph_t;

typedef struct {
    const glyph_t *glyphs; // Triés par code.
    const uint8_t *bits;
    int count;
    int cap_top, cap_height; // Place des majuscules, pour centrer un texte en hauteur.
} font_t;

// Faux si un caractère n'est pas dans la police : il ne serait pas dessiné.
bool font_has(const font_t *font, const char *text);

// Textes droits : ponctuation, chiffres et lettres d'Europe de l'Ouest.
extern const font_t font_small, font_medium, font_title, font_button;
extern const font_t font_notice; // Plus maigre que font_small : les phrases de la feuille.

// Textes en courbe, dessinés trois fois trop grands : paint_text_arc les réduit et les tourne.
#define ARC_NAME_SIZE 78
#define ARC_TIME_SIZE 66
extern const font_t font_arc_name, font_arc_chosen; // Nom d'une plage, non choisie ou choisie.
extern const font_t font_arc_time;                  // Chiffres et « : » seulement.

// L'heure au centre : une police par caractère, du plus maigre au plus gras. Chiffres et « : » seulement.
#define CLOCK_FONTS 5
extern const font_t font_clock[CLOCK_FONTS];
