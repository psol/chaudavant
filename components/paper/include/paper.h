// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le M5Paper v1.1 tenu en portrait : son écran eInk, son écran tactile et sa molette. Ce composant ne sait pas ce qu'il
// montre, ni ce que veut dire un geste. Il l'annonce, depuis ses propres tâches.

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "paint.h"

#define PAPER_WIDTH 540
#define PAPER_HEIGHT 960

// La carte microSD partage le bus de l'écran : ne pas s'en servir entre paper_show() et `drawn`.
#define PAPER_SPI_HOST SPI2_HOST
#define PAPER_CARD_SELECT GPIO_NUM_4

typedef enum {
    WHEEL_UP,
    WHEEL_PRESS,
    WHEEL_DOWN,
} wheel_t;

typedef struct {
    // Le doigt se pose, puis un point toutes les 21 ms environ tant qu'il reste posé, même immobile. `ms` est l'heure de la
    // mesure.
    void (*touched)(int x, int y, uint32_t ms);
    void (*moved)(int x, int y, uint32_t ms);
    void (*lifted)(void);
    void (*wheel)(wheel_t direction);
    void (*drawn)(void);           // Le dessin lancé par paper_show() est fini, ou a échoué.
} paper_events_t;

// Démarre tout. La mémoire NVS est déjà prête : elle contient la calibration du toucher. Faux si un élément matériel ne
// répond pas.
bool paper_init(const paper_events_t *events);

typedef enum {
    PAPER_CHANGES, // Seulement les zones changées, et celles qu'un mode rapide a salies.
    PAPER_WHOLE,   // Tout l'écran, avec un clignotement.
    // Seulement les zones changées, vite. L'image précédente laisse des traces, jusqu'au prochain dessin PAPER_CHANGES.
    PAPER_FAST,
} paper_mode_t;

// Montre cette page, de PAPER_WIDTH sur PAPER_HEIGHT. Rend la main une fois l'image transférée. Attendre `drawn` avant le
// dessin suivant. La première fois, et après une panne de l'écran, tout l'écran se redessine.
void paper_show(const page_t *page, paper_mode_t mode);
