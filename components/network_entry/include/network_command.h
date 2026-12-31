// SPDX-License-Identifier: MPL-2.0
#pragma once

// La commande `wifi` de la console USB.

#include "esp_err.h"
#include "network.h"

// Le firmware fournit read_server : il note lui-même le résultat dans son état.
esp_err_t network_command_register(server_reading_t (*read_server)(void));
