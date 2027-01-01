// SPDX-License-Identifier: MPL-2.0
#pragma once

// La commande `plug` de la console USB : mettre une prise en service, activer ou couper son WiFi.

#include "esp_err.h"

// La boucle principale et plug_task doivent être démarrées avant la première commande.
esp_err_t plug_command_register(void);
