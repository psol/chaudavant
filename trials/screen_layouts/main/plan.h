// SPDX-License-Identifier: MPL-2.0
#pragma once

// Plages, choix par jour et programmation qui en découle. Fonctions pures.
// Une heure est un nombre de minutes, de 0 à 1440.

#include <stdbool.h>
#include <stdint.h>

#define MAX_SLOTS 6
#define DAY_COUNT 7  // Le jour 0 est aujourd'hui.
#define DAY_END 1440
#define DAY_AFTER 30  // Temps pendant lequel la journée exécutée reste affichée (AFF-11).
#define SLOT_MIN 15  // Durée minimale d'une plage (SAI-08).

typedef struct {
    int16_t start, end;
} span_t;

typedef struct {
    int count;  // Nombre de plages, de 3 à MAX_SLOTS.
    span_t slots[MAX_SLOTS];
    // Si l'on n'agit qu'à partir de demain, aujourd'hui garde les heures d'origine.
    bool today_frozen;
    span_t today[MAX_SLOTS];
    uint8_t active[DAY_COUNT];  // Un bit par plage.
} plan_t;

typedef struct {
    span_t spans[MAX_SLOTS];
    int count;
} schedule_t;

// Les plages dans l'ordre du temps (AFF-09). À égalité, la plus courte d'abord.
void plan_order(const plan_t *plan, int day, int *slots);

bool plan_is_active(const plan_t *plan, int day, int slot);
span_t plan_span(const plan_t *plan, int day, int slot);

// Union des plages actives, dans l'ordre (PLG-02).
schedule_t plan_union(const plan_t *plan, int day);

// La prise ne contient qu'une journée : aujourd'hui s'il y reste un allumage ou une extinction,
// sinon demain.
int plan_plug_day(const plan_t *plan, int now);
// Jour affiché sans choix de l'utilisateur : aujourd'hui jusqu'à 30 minutes après la dernière plage,
// puis demain (AFF-11).
int plan_shown_day(const plan_t *plan, int now);
bool schedule_equal(const schedule_t *a, const schedule_t *b);

// Vrai si la plage est active et allume la prise en ce moment.
bool plan_is_running(const plan_t *plan, int slot, int now);
