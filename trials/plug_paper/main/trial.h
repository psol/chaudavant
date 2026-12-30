// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le déroulé de l'essai du ticket #11, découpé en sessions. Entre deux sessions, le M5Paper est en
// veille profonde : tout ce qui doit survivre est dans trial_state_t.
//
// Ce fichier ne dépend que de plug_link et de trial_port_t : il se vérifie sur l'hôte avec une
// prise simulée.

#include <stdbool.h>
#include <stdint.h>

#include "plug_link.h"

#define TRIAL_JOB_MAX 20

typedef struct {
    int64_t (*now_ms)(void);  // Continue pendant la veille profonde.
    void (*wait_ms)(int ms);
    void (*say)(const char *format, ...) __attribute__((format(printf, 1, 2)));
} trial_port_t;

typedef struct {
    plug_address_t address;
    int step;
    int checks, failures;     // Vérifications faites, et celles qui ont échoué.
    int retries;              // Connexions réussies, mais pas du premier coup.
    int64_t plan_offset_ms;   // Heure simulée de la prise moins l'heure du M5Paper.
    int64_t time_jump_s;      // À ajouter à l'heure de la prise pour lui rendre la vraie. 0 : inconnue.
    int jobs[TRIAL_JOB_MAX];  // Identifiants des tâches dans la prise.
    bool changed;             // La programmation modifiée est en place.
} trial_state_t;

void trial_init(const trial_port_t *port);

// Lit la prise, puis l'allume. true : elle annonce qu'elle est allumée.
bool trial_begin(trial_state_t *state, const plug_address_t *address);

// Fait une session et passe à la suivante. Rend le temps de veille avant elle, en
// millisecondes, ou -1 quand l'essai est fini.
int64_t trial_step(trial_state_t *state);

// Efface les tâches, éteint la prise et lui rend son heure.
bool trial_clean(trial_state_t *state);

int trial_step_count(void);
