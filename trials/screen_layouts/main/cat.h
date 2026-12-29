// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les états du logo utilisés par les maquettes. Le dessin est dans cat.c, sous sa propre licence.

#include <stdint.h>

#define CAT_WIDTH 200
#define CAT_HEIGHT 166

typedef enum { CAT_ASLEEP, CAT_WARM, CAT_ALERT, CAT_MAIN, CAT_COUNT } cat_t;

extern const uint8_t cat_bits[CAT_COUNT][CAT_HEIGHT * CAT_WIDTH / 8];
