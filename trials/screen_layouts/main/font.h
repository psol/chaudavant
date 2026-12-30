// SPDX-License-Identifier: MPL-2.0
#pragma once

// Polices préparées par make_assets.py : un bit par pixel, chaque ligne complétée à l'octet.

#include <stdint.h>

typedef struct {
    uint16_t code;
    uint32_t offset;
    uint8_t width, height;
    int8_t left, top;  // Depuis le coin du texte.
    uint8_t advance;
} glyph_t;

typedef struct {
    const glyph_t *glyphs;  // Triés par code.
    const uint8_t *bits;
    int count;
    int cap_top, cap_height;  // Place des majuscules, pour centrer un texte en hauteur.
} font_t;

extern const font_t font_small, font_medium, font_large;
extern const font_t font_notice, font_button;  // Texte et bouton d'une action proposée dans le bandeau.
// Un caractère de l'heure par police, du plus maigre au plus gras. Chiffres et « : » seulement.
#define CLOCK_FONTS 5
extern const font_t font_clock[CLOCK_FONTS];
extern const font_t font_huge;  // Chiffres et « : » seulement.
// Trois fois trop grandes, pour paint_text_arc. Les noms n'ont que les lettres des plages de l'essai.
#define ARC_NAME_SIZE 78
#define ARC_TIME_SIZE 66
extern const font_t font_arc_name, font_arc_chosen, font_arc_time;
