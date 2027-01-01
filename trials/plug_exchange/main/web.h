// SPDX-License-Identifier: MPL-2.0
#pragma once

// Mesure pour la saisie depuis un navigateur : le contrôleur ouvre son réseau WiFi et sert une page, pendant que le Bluetooth parle à
// la prise. La page charge le serveur toute seule, puis envoie son résultat.

#include <stdbool.h>

// Tourne jusqu'au résultat, 10 minutes au plus. `print_memory` est appelée à chaque étape. La tâche de la prise est démarrée. Faux si
// le réseau ou le serveur ne démarre pas.
bool web_run(void (*print_memory)(const char *when));
