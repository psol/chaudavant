// SPDX-License-Identifier: MPL-2.0
#pragma once

// La prise mise en service, retenue en flash. C'est une donnée du Bluetooth : l'état d'application sait seulement qu'il y a
// une prise.

#include <stdbool.h>

#include "plug_port.h"

bool plug_store_load(plug_address_t *address); // Faux si aucune prise n'est retenue.
bool plug_store_save(const plug_address_t *address);
