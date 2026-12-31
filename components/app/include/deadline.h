// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "app_state.h"

// La prochaine échéance, sur le compteur : la boucle principale donne alors ACTION_TIME à transition(), sans passer
// par la file. D'ici là, l'état et la vue ne changent pas sans une autre action. Quand l'effet `sleep` est rendu, c'est
// lui qui donne le réveil.
int64_t app_next_deadline(const app_state_t *state);
