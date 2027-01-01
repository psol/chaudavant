// SPDX-License-Identifier: MPL-2.0
#pragma once

// La programmation : les tâches d'une journée, telles qu'on les écrit dans la prise (EXE-03, PLG-03).
// Fonctions pures. L'algorithme est dans specs/design.md.

#include <stdbool.h>
#include <stdint.h>

#include "program.h"

#define SCHEDULE_TASK_MAX 20 // Limite de la prise, voir specs/hardware.md.

// Un allumage ou une extinction programmé.
typedef struct {
    int16_t minute;   // De 0 à DAY_END - 1.
    bool on;
    int16_t duration; // Durée de l'allumage en minutes, au plus deux jours. 0 pour une extinction.
    uint32_t days;    // Jours du mois où la tâche s'exécute : le bit 1 pour le 1er, le bit 31 pour le 31.
} schedule_task_t;

typedef struct {
    int count;
    schedule_task_t tasks[SCHEDULE_TASK_MAX];
} schedule_t;

// Journée que la prise doit contenir à cette minute : 0 pour aujourd'hui, 1 pour demain, dès que la dernière
// plage est finie. L'envoi attend le prochain réveil (AFF-11) : aucun réveil n'est prévu pour lui.
int day_to_send(const program_t *program, int minute);

// Programmation d'une journée du programme. `day` va de 0 à DAY_COUNT - 2, car la suite après minuit dépend
// du lendemain.
schedule_t schedule_for_day(const program_t *program, int day);

// Durée à donner à un allumage commandé à cette minute d'aujourd'hui, suite après minuit comprise. 0 si la
// prise doit être éteinte.
int minutes_left_on(const program_t *program, int minute);

bool schedule_task_equal(schedule_task_t a, schedule_task_t b);

// Vrai pour les mêmes tâches, dans n'importe quel ordre : la prise ne promet pas celui de l'envoi.
bool schedule_equal(const schedule_t *a, const schedule_t *b);
