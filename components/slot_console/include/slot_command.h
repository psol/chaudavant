// SPDX-License-Identifier: MPL-2.0
#pragma once

// La commande `slots` de la console USB. Tout ce composant est provisoire : le serveur web le remplacera (#30), avec slot_entry.

#include "esp_err.h"

// La boucle principale doit être démarrée avant la première commande.
esp_err_t slot_command_register(void);
