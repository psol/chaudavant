// SPDX-License-Identifier: MPL-2.0
#pragma once

// Réseau WiFi temporaire ouvert par la carte, que la prise rejoint une fois. Il remplace le
// réseau de la maison et l'application Shelly pendant la mise en service.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t setup_network_start(void);
void setup_network_stop(void);

// Objet JSON pour WiFi.SetConfig. Il contient le mot de passe : ne jamais l'écrire dans le
// journal série (SEC-03).
void setup_network_join_params(char *params, size_t size);

bool setup_network_wait_plug(uint32_t timeout_ms);

// Même appel que plug_link_call, par le WiFi temporaire.
esp_err_t setup_network_call(const char *method, const char *params, char *response,
                             size_t size);
