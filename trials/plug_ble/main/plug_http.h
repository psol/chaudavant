// SPDX-License-Identifier: MPL-2.0
#pragma once

// Commandes envoyées à la prise par le WiFi temporaire de la carte, voir network_share.

#include <stddef.h>

#include "esp_err.h"

// À appeler après network_share : retient l'adresse que la carte donnera à la prise.
esp_err_t plug_http_init(void);

// Même appel que plug_link_call. ESP_ERR_INVALID_STATE : la prise n'a pas encore d'adresse.
esp_err_t plug_http_call(const char *method, const char *params, char *response, size_t size);
