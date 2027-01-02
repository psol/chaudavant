// SPDX-License-Identifier: MPL-2.0
#pragma once

// De la page au panneau : rotation et passage de 1 à 4 bits par pixel. Sans matériel.

#include <stdint.h>

#include "it8951.h"
#include "paint.h"

// La zone du panneau qui montre ce rectangle de la page, élargie aux multiples de 4 qu'il demande.
panel_area_t panel_area(rect_t rect);

// Écrit les lignes de `area` à partir de `y`, et rend leur nombre : celles d'un octet de la page, lu une seule fois. `page` est une
// page_t. Convient à it8951_load().
int panel_rows(const void *page, panel_area_t area, int y, uint8_t *rows);
