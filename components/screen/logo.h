// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le logo principal, tiré de assets/logo/chaudavant-main.svg. Le dessin est dans logo.c, sous sa propre licence.

#include <stdint.h>

#define LOGO_WIDTH 200
#define LOGO_HEIGHT 166
// Milieu du dessin dans l'image, qui réserve de la place aux autres variantes.
#define LOGO_MIDDLE_X 109
#define LOGO_MIDDLE_Y 100

extern const uint8_t logo_bits[LOGO_HEIGHT * LOGO_WIDTH / 8];
