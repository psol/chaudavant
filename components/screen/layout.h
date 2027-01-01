// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les mesures de l'écran, en pixels. Leurs raisons sont dans specs/screen_design.md.

#define MARGIN 24
#define TITLE_Y 24     // Haut du jour affiché et de la batterie.
#define TOUCH_MARGIN 8 // On peut toucher un peu à côté d'une zone.

// L'anneau.
#define RING_X 270
#define RING_Y 440
#define RING_RADIUS 198     // Milieu du trait.
#define RING_THICKNESS 5
#define RING_GAP 6          // Du milieu du trait aux plages.
#define MORNING_DEPTH 40    // Épaisseur d'une plage du matin. Celle de l'après-midi s'en déduit.
#define RING_EDGE 236       // Bord extérieur des plages de l'après-midi.
#define LANE_GAP 4          // Blanc entre deux plages qui se chevauchent.
#define OUTLINE 3           // Bord d'une plage non choisie,
#define THIN_OUTLINE 2      // et d'une plage non choisie de moins de THIN_DEPTH d'épaisseur.
#define THIN_DEPTH 10
#define NOON_HALF_WIDTH 5   // Passage de midi : minutes de chaque côté.
#define MIDNIGHT_GAP 10     // Blanc en minutes du côté de minuit, si une autre plage arrive à midi du même côté du trait.
#define NUMBER_GAP 18       // D'un chiffre au trait, ou aux plages présentes à cette heure.
#define NUMBER_NEAR 25      // Une plage à moins de ces minutes écarte le chiffre.
#define TICK_LENGTH 10
#define TICK_WIDTH 3

// Les plages autour de l'anneau. Les autres mesures dépendent de leur nombre, voir slots_around.c.
#define SLOT_LINE 5         // Épaisseur du trait d'une plage choisie.
#define NAME_WIDTH_MAX 145  // Nom le plus large accepté, en gras, à la taille de cinq plages.
#define ARC_TIME_HEIGHT 22  // Taille de la police des heures.
#define TIME_GAP 11         // Du milieu du tiret à chaque heure.
#define DASH_HALF 4.5f
#define TIME_DEPTH 48       // Hauteur de la zone à toucher des heures, depuis celle du nom.
#define DOTS_GAP 17         // Du milieu des heures à leur souligné de points.
#define DOTS_STEP 7
#define DOT_SIZE 3

// Le semainier.
#define WEEK_X 54           // Centre du premier petit anneau.
#define WEEK_Y 864
#define WEEK_STEP 72
#define WEEK_RADIUS 20      // Bord extérieur du trait.
#define WEEK_NAME_GAP 42    // Du centre au haut du nom du jour.
#define WEEK_TOP 30         // De la zone à toucher au centre.
