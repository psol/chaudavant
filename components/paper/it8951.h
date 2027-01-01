// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le contrôleur d'écran IT8951 du M5Paper, sans bibliothèque. Une seule tâche à la fois : paper_screen.c s'en assure.
// Chaque fonction rend faux si l'écran ne répond plus.

#include <stdbool.h>

#define PANEL_WIDTH 960
#define PANEL_HEIGHT 540

// Dans le sens du panneau. x et w sont des multiples de 4.
typedef struct {
    int x, y, w, h;
} panel_area_t;

// Numéros envoyés au contrôleur, voir specs/hardware.md.
typedef enum {
    PANEL_GC16 = 2, // Efface l'image précédente. Environ 0,5 seconde.
    PANEL_A2 = 6,   // Ne passe qu'au noir et au blanc, sans effacer l'image précédente. Environ 0,15 seconde.
} panel_mode_t;

typedef bool (*panel_pixel_t)(int x, int y, const void *context); // Vrai pour un pixel noir.

// Allume et initialise l'écran. Se rappelle aussi pour repartir après un blocage.
bool it8951_init(void);
// Transfère une image vers la mémoire du contrôleur d'écran. Rien ne change encore sur l'écran.
bool it8951_load(panel_area_t area, panel_pixel_t is_black, const void *context);
// Lance le dessin d'une zone, sans attendre la fin.
bool it8951_start(panel_area_t area, panel_mode_t mode);
bool it8951_is_drawing(bool *drawing);
