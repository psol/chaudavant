// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une action : ce qui peut changer l'état, qu'elle vienne de la saisie, de l'horloge, de la prise ou de l'écran.

#include <stdint.h>

// Comment la file traite l'action.
typedef enum {
    ACTION_SINGLE,   // Appui, horloge, prise : toujours gardée, livrée dans l'ordre et sans attendre.
    ACTION_REPEATED, // Pas d'un geste répétitif, molette tenue ou glissé : livrée au rythme de l'écran.
    ACTION_RELEASED, // L'utilisateur relâche : abandonne la répétition en attente.
    ACTION_DRAWN,    // Dessin terminé : l'écran montre l'image.
} action_role_t;

typedef struct {
    action_role_t role;
    // Le sens de l'action, que la file ne lit pas, pas plus que `value`.
    // C'est un int d'attente. Le ticket #19 définira les types, avec l'état et ses transitions, et le remplacera par une
    // énumération.
    int type;
    // Pour un glissé, l'heure visée et non un écart : une répétition abandonnée ne fausse pas la suivante.
    int32_t value;
} action_t;

// La file garde une copie : l'émetteur peut être une autre tâche, et sa variable n'existe plus à la lecture. Une action
// reste donc petite. Des données plus grandes restent chez l'émetteur, et l'action dit seulement qu'elles sont prêtes.
_Static_assert(sizeof(action_t) <= 16, "Une action est copiée : elle doit rester petite");
