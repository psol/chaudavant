// SPDX-License-Identifier: MPL-2.0
#pragma once

// Demande le réseau WiFi et son mot de passe, puis essaie la connexion. Le dialogue ne connaît ni la
// console, ni le WiFi : le port les fournit. Le mot de passe n'est jamais affiché (SEC-03).

#include <stdbool.h>

#include "network.h"

typedef struct {
    char (*read_character)(void); // Attend un caractère.
    void (*write)(const char *text);
    bool (*start_mode)(void); // Le contrôleur ne dort pas et n'utilise pas le WiFi. Faux s'il est occupé.
    void (*end_mode)(void);
    bool (*save)(const char *name, const char *password);
    server_reading_t (*read_server)(void);
} network_dialog_port_t;

void network_dialog_run(const network_dialog_port_t *port);
