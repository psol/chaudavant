// SPDX-License-Identifier: MPL-2.0
#pragma once

// La liaison Bluetooth avec la prise : recherche, connexion et messages JSON-RPC de Shelly, sans appairage. Le code se
// limite au BLE 4.2, celui du M5Paper. Chaque fonction attend la fin de l'opération. À n'appeler que de plug_task.

#include <stdbool.h>
#include <stddef.h>

#include "plug_port.h"
#include "provisioning.h"

bool plug_link_init(void);

// Les appareils Shelly à portée, le signal le plus fort d'abord. Rend leur nombre.
int plug_link_search(found_plug_t found[PLUG_FOUND_MAX]);

// Comme dans plug_port_t.
bool plug_link_connect(const plug_address_t *address);
void plug_link_disconnect(void);
bool plug_link_call(const char *method, const char *params, char *response, size_t size);
