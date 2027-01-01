// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "paint.h"

// Deux pixels sur deux, en quinconce.
static inline bool is_dot(int x, int y)
{
    return x % PAINT_DOTS_STEP < 2 && y % PAINT_DOTS_STEP < 2 && (x / PAINT_DOTS_STEP + y / PAINT_DOTS_STEP) % 2 == 0;
}

// Hors de la page, ne fait rien.
static inline void set_pixel(page_t *page, int x, int y, ink_t ink)
{
    if ((unsigned)x >= (unsigned)page->width || (unsigned)y >= (unsigned)page->height) {
        return;
    }
    uint8_t mask = 0x80 >> (x % 8);
    uint8_t *byte = &page->bits[y * ((page->width + 7) / 8) + x / 8];
    bool black = ink == PAINT_BLACK || (ink == PAINT_DOTS && is_dot(x, y));
    *byte = black ? *byte | mask : *byte & ~mask;
}
