// SPDX-License-Identifier: MPL-2.0
#pragma once

// Accès direct au contrôleur d'écran IT8951, sans bibliothèque : on mesure le matériel, pas
// les attentes ajoutées par M5EPD ou M5GFX. À appeler depuis une seule tâche.

#include <stdbool.h>
#include <stdint.h>

#define EPD_WIDTH 960
#define EPD_HEIGHT 540
#define EPD_BLACK 0
#define EPD_WHITE 15

// Numéros envoyés au contrôleur. Le 6 se comporte comme A2 et le 7 comme DU4, à l'inverse des
// noms de M5EPD : voir specs/hardware.md.
typedef enum {
    EPD_MODE_INIT = 0,
    EPD_MODE_DU = 1,
    EPD_MODE_GC16 = 2,
    EPD_MODE_GL16 = 3,
    EPD_MODE_6 = 6,
    EPD_MODE_7 = 7,
} epd_mode_t;

// x et w sont des multiples de 4.
typedef struct {
    int x, y, w, h;
} epd_rect_t;

// Donne le gris (0 à 15) d'un pixel de l'écran.
typedef uint8_t (*epd_shader_t)(int x, int y, const void *context);

// Allume et initialise l'écran. Se rappelle aussi pour repartir après un blocage.
bool epd_init(void);
bool epd_set_write_clock(int hz);

// Transfert de l'image vers la mémoire du contrôleur. Rien ne change à l'écran.
bool epd_fill(epd_rect_t rect, uint8_t shade);
bool epd_load(epd_rect_t rect, epd_shader_t shader, const void *context);

// Lance le dessin d'une zone, sans attendre la fin du précédent.
bool epd_start(epd_rect_t rect, epd_mode_t mode);

// Un bit par moteur de dessin (LUT) actif : 0 veut dire que tout est fini.
bool epd_active(uint16_t *engines);
bool epd_wait_idle(void);

bool epd_overlap(epd_rect_t a, epd_rect_t b);
epd_rect_t epd_union(epd_rect_t a, epd_rect_t b);
