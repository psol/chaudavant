// SPDX-License-Identifier: MPL-2.0
#pragma once

// La commande `wifi` de la console USB.

#include "esp_err.h"
#include "network.h"

// Fournis par le firmware. Le produit ouvre MODE_ENTRY avec start_technical_mode() et donne read_time_server(), qui note le
// résultat dans l'état.
typedef struct {
    bool (*start_mode)(void);
    void (*end_mode)(void);
    server_reading_t (*read_server)(void);
} network_command_functions_t;

esp_err_t network_command_register(const network_command_functions_t *functions);
