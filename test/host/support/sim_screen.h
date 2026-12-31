// SPDX-License-Identifier: MPL-2.0
#pragma once

// Écran simulé, lent comme un écran eInk. Le code du produit y charge une image, puis lance le dessin d'une
// zone. Le nouveau contenu ne se voit qu'à la fin du dessin.
//
//     sim_screen_t screen;
//     sim_screen_init(&screen, &clock, 540, 960);
//     screen.draw_ms = 3000;                          // Un écran très lent.
//     ... le produit charge et dessine ...
//     reference_check(&screen.shown, "ring_two_slots", REFERENCE_PLAIN);

#include <stdbool.h>
#include <stdint.h>

#include "image.h"
#include "sim_clock.h"

// Durées mesurées pour tout l'écran, voir specs/hardware.md.
#define SIM_SCREEN_A2_MS 150
#define SIM_SCREEN_DU_MS 250
#define SIM_SCREEN_GC16_MS 461

#define SIM_SCREEN_DRAWINGS 16

typedef struct {
    int x, y, width, height;
} sim_area_t;

typedef struct {
    sim_clock_t *clock;
    int draw_ms;       // Durée d'un dessin, réglable à tout moment. SIM_SCREEN_A2_MS au départ.
    image_t loaded;    // Mémoire du contrôleur d'écran.
    image_t shown;     // Ce que l'utilisateur voit. À lire après sim_screen_update().
    struct {
        bool busy;
        sim_area_t area;
        int64_t end_us;
    } drawings[SIM_SCREEN_DRAWINGS];
    int draw_count;     // Dessins lancés, pour compter l'énergie.
    // Dessins lancés sur une zone encore en cours de dessin. Le vrai écran devient alors illisible : un test
    // vérifie que ce nombre reste à 0.
    int overlap_count;
} sim_screen_t;

void sim_screen_init(sim_screen_t *screen, sim_clock_t *clock, int width, int height);
void sim_screen_free(sim_screen_t *screen);

// Donne le gris d'un pixel, de 0 (noir) à 255 (blanc).
typedef uint8_t (*sim_shader_t)(int x, int y, const void *context);

void sim_screen_load(sim_screen_t *screen, sim_area_t area, sim_shader_t shader, const void *context);
void sim_screen_start(sim_screen_t *screen, sim_area_t area);  // Rend la main tout de suite.

void sim_screen_update(sim_screen_t *screen);    // Met `shown` à jour, à l'heure du test.
bool sim_screen_is_idle(sim_screen_t *screen);
void sim_screen_wait_idle(sim_screen_t *screen);  // Fait avancer le temps jusqu'à la fin des dessins.
