// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce qui se déduit de l'état, chaque valeur à un seul endroit. Fonctions pures.

#include <stdbool.h>

#include "app_state.h"

// Un problème bloquant : rien ne peut être programmé (AFF-04). Du plus au moins prioritaire.
typedef enum {
    BLOCKED_NOT,
    BLOCKED_NO_TIME,     // Heure inconnue.
    BLOCKED_LOST,        // Réglages perdus, et aucune prise remise en service depuis.
    BLOCKED_NO_PLUG,     // Aucune prise mise en service.
    BLOCKED_UNREACHABLE, // Prise inaccessible.
} blocked_t;

blocked_t app_blocked(const app_state_t *state);

// Les problèmes présents qu'on peut ignorer, annoncés ou non.
unsigned app_problems(const app_state_t *state);
// Celui que montre le bandeau, 0 si aucun.
unsigned app_visible_problem(const app_state_t *state);

// Le jour affiché : 0 pour aujourd'hui (AFF-11).
int app_shown_day(const app_state_t *state);

// Un changement de l'utilisateur n'est pas encore dans la prise, pour la journée qu'elle doit contenir (AFF-17).
bool app_is_modified(const app_state_t *state);

// Vrai si la prise doit être allumée maintenant, selon ce programme.
bool app_is_planned_on(const app_state_t *state, const program_t *program);
// Vrai si la prise est allumée maintenant. Avant la première lecture, on suppose qu'elle suit son programme.
bool app_plug_is_on(const app_state_t *state);
// Un geste a mis la prise dans un état contraire au programme (AFF-15).
bool app_plug_is_by_hand(const app_state_t *state);

typedef enum {
    EFFECT_NONE,
    EFFECT_TURNS_ON,
    EFFECT_TURNS_OFF,
} plug_effect_t;

// Ce que les changements pas encore envoyés vont faire tout de suite à la prise (SAI-11).
plug_effect_t app_immediate_effect(const app_state_t *state);
