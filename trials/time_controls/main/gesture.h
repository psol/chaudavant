// SPDX-License-Identifier: MPL-2.0
#pragma once

// Interprétation des gestes qui règlent une heure. Fonctions pures : ni écran, ni horloge.
// Une heure est un nombre de minutes, de 0 à 1439.

#include <stdbool.h>
#include <stdint.h>

#define DAY_MINUTES 1440

typedef struct {
    int step_minutes;     // Pas du geste tournant.
    int segment_px;       // Longueur du trait qui donne une direction : plus long, plus lisse.
    int neutral_px;       // On n'agit qu'à cette distance du point de départ.
    int turn_minutes;     // Valeur d'un tour.
    bool speed_counts;    // Tourner plus vite fait avancer plus loin, pour le même tour.
} gesture_settings_t;

// Geste tournant. On suit la courbure du trait et non un centre : on peut donc tourner
// n'importe où, et se déplacer en tournant (idée de Curve Dial).
typedef struct {
    float start_x, start_y;
    float anchor_x, anchor_y;
    bool engaged;      // Sorti de la zone neutre.
    bool has_heading;
    float heading;     // Direction du dernier segment, en radians.
    int64_t anchor_us;
    float turn_speed;  // Vitesse lissée, en tours par seconde.
    float exact;       // Heure exacte, avant l'arrondi au pas.
    int value;
} dial_t;

void dial_begin(dial_t *dial, float x, float y, int value);
void dial_move(dial_t *dial, const gesture_settings_t *settings, float x, float y,
               int64_t at_us);

// Cadran à anneaux : 0 à 11 h au centre, 12 à 23 h au milieu, les minutes au bord. Un appui règle
// l'anneau touché. Un trait peut aussi régler l'heure, puis les minutes : tourner sur l'anneau
// change l'heure, tirer droit la fige et mène aux minutes, même en traversant tout le cadran.
typedef struct {
    float center_x, center_y;
    int center_px;   // Plus près du centre, l'angle n'est pas fiable : on n'agit pas.
    int hours_px;    // Début de l'anneau de 12 à 23 h.
    int minutes_px;  // Début de l'anneau des minutes.
} rings_t;

typedef enum { TRACE_START, TRACE_HOUR, TRACE_FROZEN, TRACE_MINUTES } trace_state_t;

// Un point du trait, et l'heure réglée à ce moment.
typedef struct {
    float x, y;
    int hour;
} trace_point_t;

#define TRACE_POINTS 96

typedef struct {
    const rings_t *rings;
    trace_state_t state;
    bool afternoon;  // Le trait a commencé sur l'anneau de 12 à 23 h.
    int sector;      // De 0 à 11, ou -1.
    trace_point_t points[TRACE_POINTS];
    int count;
    int value;
} trace_t;

void trace_begin(trace_t *trace, const rings_t *rings, int value);
void trace_move(trace_t *trace, float x, float y);

// Molette : l'heure suivante ou précédente. `repeats` compte les pas depuis que la molette est
// tenue : après quelques pas fins, on avance par demi-heures rondes.
int wheel_move(int value, int direction, int repeats, int step_minutes);

// Cadran qui s'ouvre sous le doigt, posé n'importe où dessus. Le doigt traverse donc des anneaux
// qu'il ne vise pas : une heure n'est choisie que s'il y ralentit. Un trait rapide vers le bord ne
// change que les minutes.
typedef struct {
    const rings_t *rings;
    int pause_ms;             // Temps passé au même endroit pour choisir une heure.
    float start_x, start_y;
    bool moved;               // Le doigt a assez bougé : ce n'est plus un simple appui.
    bool crossed_hours;       // Il est passé sur les heures : le bord règle alors les minutes.
    bool on_minutes;
    bool hour_chosen;
    int64_t hour_us;          // Depuis quand cette heure est choisie.
    int steady_hour;          // Dernière heure tenue assez longtemps, ou -1.
    float rest_x, rest_y;     // Où le doigt ralentit, et depuis quand.
    int64_t rest_us;
    float x, y;
    int sector;               // Des minutes, ou -1.
    int value;
} popup_t;

void popup_begin(popup_t *popup, const rings_t *rings, int pause_ms, float x, float y, int value);
void popup_move(popup_t *popup, float x, float y, int64_t at_us);

// Au lâcher : si aucune heure n'a été choisie, prend celle qui est sous le doigt.
void popup_end(popup_t *popup);
