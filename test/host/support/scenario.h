// SPDX-License-Identifier: MPL-2.0
#pragma once

// Parcours : une suite de gestes, d'attentes et de vérifications, à des heures fixées.
//
//     scenario_t scenario;
//     scenario_init(&scenario, &clock);
//     scenario_tap(&scenario, 270, 840);
//     scenario_wait(&scenario, 10000);
//     scenario_call(&scenario, check_sent, &plug);     // Une vérification, ou une panne de la prise.
//     scenario_wheel(&scenario, SCENARIO_WHEEL_UP);
//
// Chaque geste ajouté suit le précédent. Il y a deux façons de le jouer :
// - scenario_play() avance l'horloge et livre chaque geste au code testé ;
// - si le code testé a sa propre boucle, son pilote simulé prend les gestes avec scenario_next().
// Un geste non lu à temps reste dans la file, comme avec le vrai écran tactile.

#include <stdbool.h>
#include <stdint.h>

#include "random_runs.h"
#include "sim_clock.h"

#define SCENARIO_EVENTS 4096
#define SCENARIO_TAP_MS 80      // Durée d'un appui.
#define SCENARIO_SAMPLE_MS 21   // L'écran tactile donne une position toutes les 21 ms, voir specs/hardware.md.

typedef enum { SCENARIO_WHEEL_UP, SCENARIO_WHEEL_PRESS, SCENARIO_WHEEL_DOWN } scenario_wheel_t;

typedef enum {
    SCENARIO_TOUCH,        // Le doigt est posé en x, y.
    SCENARIO_LIFT,         // Le doigt se lève.
    SCENARIO_WHEEL,        // La molette est appuyée dans un sens.
    SCENARIO_WHEEL_LIFT,   // Elle est relâchée.
    SCENARIO_CALL,         // Appelle une fonction du test. N'arrive jamais au code testé.
} scenario_kind_t;

typedef void (*scenario_call_t)(void *context);

typedef struct {
    scenario_kind_t kind;
    int64_t at_us;  // Sur l'horloge du test.
    int x, y;
    scenario_wheel_t wheel;
    scenario_call_t call;
    void *context;
} scenario_event_t;

typedef struct {
    sim_clock_t *clock;
    int64_t end_us;  // Heure du prochain geste à ajouter.
    int count, played;
    scenario_event_t events[SCENARIO_EVENTS];
} scenario_t;

// Un point d'un tracé du doigt. ms part du début du tracé.
typedef struct {
    int ms, x, y;
} sim_stroke_point_t;

#define STROKE_POINTS 1024
typedef struct {
    int count;
    sim_stroke_point_t points[STROKE_POINTS];
} sim_stroke_t;

void scenario_init(scenario_t *scenario, sim_clock_t *clock);

// Écrire le parcours -------------------------------------------------------------------------------

void scenario_wait(scenario_t *scenario, int64_t ms);
void scenario_tap(scenario_t *scenario, int x, int y);
void scenario_wheel(scenario_t *scenario, scenario_wheel_t wheel);
void scenario_stroke(scenario_t *scenario, const sim_stroke_t *stroke);
void scenario_call(scenario_t *scenario, scenario_call_t call, void *context);

// Geste au hasard dans un écran : appui, tracé, molette ou attente.
void scenario_random_gesture(scenario_t *scenario, random_t *random, int width, int height);

// Le jouer -----------------------------------------------------------------------------------------

// Fait avancer le code testé, et l'horloge avec lui, jusqu'à until_us. NULL : l'horloge avance d'un coup.
typedef void (*scenario_advance_t)(int64_t until_us, void *context);
typedef void (*scenario_deliver_t)(const scenario_event_t *event, void *context);

void scenario_play(scenario_t *scenario, scenario_advance_t advance, scenario_deliver_t deliver, void *context);

// Rend le prochain geste si son heure est passée. Les vérifications dues sont faites en chemin.
bool scenario_next(scenario_t *scenario, scenario_event_t *event);
bool scenario_is_over(const scenario_t *scenario);
int64_t scenario_next_us(const scenario_t *scenario);  // INT64_MAX à la fin.

// Tracés ---------------------------------------------------------------------------------------------

void sim_stroke_begin(sim_stroke_t *stroke, int x, int y);
void sim_stroke_line(sim_stroke_t *stroke, int x, int y, int ms);  // Droit jusqu'à x, y, en `ms`.
// Tourne autour d'un centre, depuis le dernier point. degrees est positif dans le sens des aiguilles.
void sim_stroke_turn(sim_stroke_t *stroke, int center_x, int center_y, int degrees, int ms);
void sim_stroke_hold(sim_stroke_t *stroke, int ms);

// Tracé enregistré sur le M5Paper : un point par ligne, « ms,x,y ». Une ligne vide, ou qui commence par #,
// est ignorée. Une erreur fait échouer le test.
void sim_stroke_read(sim_stroke_t *stroke, const char *path);
