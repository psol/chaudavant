// SPDX-License-Identifier: MPL-2.0
#pragma once

// La file d'actions, seul chemin des autres tâches vers l'état. Elle garde tout, dans l'ordre : un appui pendant que
// l'écran se redessine compte (SAI-02). Le cadran trie lui-même les mouvements du doigt, voir dial.h.
// Sans matériel ni horloge. Elle n'a pas de verrou : plusieurs tâches y déposent, donc la boucle principale l'entoure
// d'une seule fonction, qui prend le verrou, dépose l'action et réveille la boucle. Voir specs/design.md.

#include <stdbool.h>
#include <stddef.h>

#include "action.h"

#define ACTION_QUEUE_SIZE 32 // Un doigt posé donne un point toutes les 21 ms : plus de 0,6 seconde, le calcul d'une image.

typedef struct {
    action_t actions[ACTION_QUEUE_SIZE];
    size_t first, count;
} action_queue_t;

void action_queue_init(action_queue_t *queue);

// Dépose une action. Rend faux si la file est pleine : l'action n'est pas gardée.
bool action_queue_push(action_queue_t *queue, action_t action);

// Retire au plus `max` actions, dans l'ordre. À appliquer ensemble, avant de dessiner.
size_t action_queue_pop(action_queue_t *queue, action_t *actions, size_t max);

// Vrai si une action attend.
bool action_queue_is_ready(const action_queue_t *queue);
