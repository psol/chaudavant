// SPDX-License-Identifier: MPL-2.0
#pragma once

// La file d'actions, seul chemin des autres tâches vers l'état. Elle absorbe la lenteur de l'écran (SAI-02) :
// pendant un geste répétitif, l'état ne dépasse jamais ce qui est affiché ou en train de se dessiner.
// Sans matériel ni horloge. Elle n'a pas de verrou : plusieurs tâches y déposent, donc la boucle principale l'entoure
// d'une seule fonction, qui prend le verrou, dépose l'action et réveille la boucle. Voir specs/design.md.
//
// La boucle principale :
//
//     count = action_queue_pop(&queue, actions, ACTION_QUEUE_SIZE);
//     ... appliquer ces actions à l'état ...
//     si l'image change et que l'écran est libre :
//         action_queue_drawing_started(&queue);
//         ... lancer le dessin ; à la fin, même en cas d'erreur, l'écran dépose ACTION_DRAWN ...
//     ... appliquer ACTION_TIME si une échéance est arrivée. La boucle ne dépose rien elle-même : si la file était
//         pleine, elle s'attendrait ...
//     ... si action_queue_is_ready(&queue) est faux, dormir jusqu'à la prochaine action déposée
//         ou la prochaine échéance ...

#include <stdbool.h>
#include <stddef.h>

#include "action.h"

#define ACTION_QUEUE_SIZE 32 // Bien plus que d'appuis possibles entre deux tours de la boucle.

typedef struct {
    action_t actions[ACTION_QUEUE_SIZE]; // Toutes les actions en attente, sauf la répétition.
    size_t first, count;
    action_t repeated; // La dernière répétition reçue, si has_repeated.
    bool has_repeated;
    bool drawing;
} action_queue_t;

void action_queue_init(action_queue_t *queue);

// Dépose une action. Une nouvelle répétition remplace celle qui attend. Rend faux si la file est pleine :
// l'action n'est pas gardée, mais un relâchement ou un dessin terminé a quand même son effet sur la répétition.
bool action_queue_push(action_queue_t *queue, action_t action);

// Un dessin commence : la répétition attendra sa fin. Un seul dessin à la fois.
// C'est un appel, alors que la fin du dessin est une action (ACTION_DRAWN) : la boucle principale lance elle-même le
// dessin, et l'état n'a rien à apprendre. La fin, elle, vient de l'extérieur, réveille la boucle et intéresse l'état.
void action_queue_drawing_started(action_queue_t *queue);

// Retire au plus `max` actions, dans l'ordre. Il y a au plus une répétition, toujours la dernière : elle ne
// retarde pas les autres. À appliquer ensemble, avant de dessiner.
size_t action_queue_pop(action_queue_t *queue, action_t *actions, size_t max);

// Vrai si action_queue_pop() rendrait une action. Une répétition qui attend la fin d'un dessin ne compte pas.
bool action_queue_is_ready(const action_queue_t *queue);
