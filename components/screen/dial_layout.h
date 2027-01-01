// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les mesures du cadran, en pixels depuis son centre. Leurs raisons sont dans specs/screen_design.md.

// Où va le centre : sous le doigt, sans dépasser ces limites. Deux hauteurs, selon la moitié de l'écran touchée.
#define DIAL_X_MIN 236
#define DIAL_X_MAX 304
#define DIAL_TOP_MIN 236
#define DIAL_TOP_MAX 244
#define DIAL_BOTTOM_MIN 700
#define DIAL_BOTTOM_MAX 724

// Le dessin.
#define DIAL_BACKGROUND 236
#define DIAL_MORNING_INNER 70
#define DIAL_MORNING_OUTER 106
#define DIAL_LINE 112        // Milieu du trait. C'est aussi la limite, au toucher, entre le matin et l'après-midi.
#define DIAL_LINE_THICKNESS 5
#define DIAL_AFTERNOON_INNER 118
#define DIAL_AFTERNOON_OUTER 158
#define DIAL_MINUTES_INNER 162
#define DIAL_MINUTES_OUTER 214
#define DIAL_HALO 2          // Blanc autour des chiffres des minutes, au milieu des points.
#define DIAL_CELL_DEGREES 13 // Demi-largeur d'une case choisie.
#define DIAL_START_Y (-38)   // Haut de « Début », au-dessus du nom,
#define DIAL_NAME_Y (-8)     // du nom de la plage,
#define DIAL_END_Y 17        // et de « Fin », au-dessous.

// Le toucher.
#define DIAL_CENTER 45       // Plus près, l'angle du doigt n'est pas fiable : rien ne change.
#define DIAL_MINUTES 160     // Limite entre les heures et les minutes.
#define DIAL_EDGE 240        // Avec TOUCH_MARGIN, 248.
#define DIAL_START 30        // Le doigt qui a ouvert le cadran n'agit qu'après s'être déplacé d'autant.
#define DIAL_REST 8          // Il s'attarde s'il reste dans ce rayon
#define DIAL_REST_MS 100     // pendant ce temps.
// Près d'une limite, un tremblement ne change pas le choix.
#define DIAL_STEADY_DEGREES 4
#define DIAL_STEADY 6
