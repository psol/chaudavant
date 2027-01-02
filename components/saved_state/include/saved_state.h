// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'état enregistré en flash, écrit en JSON pour survivre à une mise à jour du firmware (PLG-05). Un champ inconnu est ignoré, et un
// champ absent vaut zéro : on peut en ajouter et en retirer. Ne jamais donner un autre sens à un nom déjà utilisé.
// Ne pas y mettre le réseau WiFi : l'état circule entre les tâches, et le mot de passe pourrait finir dans un journal (SEC-03).

#include <stddef.h>

#include "app_state.h"

// Fonctions pures. Le texte est à libérer avec free(). NULL s'il n'y a plus de mémoire.
char *saved_state_write(const app_saved_t *saved);
// Faux, et des zéros, si quelque chose ne va pas : rien n'est repris d'un texte abîmé.
bool saved_state_read(const char *text, size_t size, app_saved_t *saved);
