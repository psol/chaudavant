// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les messages à la prise, un par fonction. Une liaison doit être ouverte. Les constats sur ces messages sont dans
// specs/hardware.md, « Shelly Plug M Gen3 ».

#include <stdbool.h>
#include <stdint.h>

#include "plug_port.h"
#include "plug_record.h"

typedef enum {
    PLUG_DONE,
    PLUG_REFUSED, // La prise a répondu par une erreur, ou par un texte incompréhensible.
    PLUG_LINK_LOST,
} plug_answer_t;

// Une tâche de la prise. `known` est faux si le contrôleur n'a pas pu l'écrire : `task` est alors sans valeur.
typedef struct {
    int id;
    bool known;
    schedule_task_t task;
} plug_task_t;

typedef struct {
    plug_report_t report;
    int utc_offset; // Décalage de son fuseau, en secondes. Sans valeur si elle n'a pas l'heure.
    int task_count;
    plug_task_t tasks[SCHEDULE_TASK_MAX];
} plug_reading_t;

// Lit la programmation, la sortie, puis l'heure.
plug_answer_t plug_read(const plug_port_t *port, plug_reading_t *reading);
// Relit seulement la sortie. `plug_time` est l'heure de la prise, pour calculer la durée qui reste.
plug_answer_t plug_read_output(const plug_port_t *port, int64_t plug_time, plug_report_t *report);

plug_answer_t plug_add_task(const plug_port_t *port, schedule_task_t task);
plug_answer_t plug_delete_task(const plug_port_t *port, int id);
// Allume pour cette durée, ou éteint.
plug_answer_t plug_turn_on(const plug_port_t *port, int seconds);
plug_answer_t plug_turn_off(const plug_port_t *port);

plug_answer_t plug_set_time(const plug_port_t *port); // L'heure du contrôleur.
plug_answer_t plug_set_zone(const plug_port_t *port); // Le fuseau de la v1, voir local_time.h.

// Active le point d'accès de la prise, ou coupe toutes ses connexions WiFi (SEC-01). Relit ensuite la configuration :
// PLUG_REFUSED si elle n'a pas changé.
plug_answer_t plug_set_wifi(const plug_port_t *port, bool enabled);

// Vrai dans `supported` pour une Shelly Plug M Gen3 en firmware 1.x. La version 2.x demande un appairage.
plug_answer_t plug_read_model(const plug_port_t *port, bool *supported);
