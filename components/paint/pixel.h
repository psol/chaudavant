// SPDX-License-Identifier: MPL-2.0
#pragma once

#include "paint.h"

// Hors de la page, ne fait rien.
static inline void set_pixel(page_t *page, int x, int y, ink_t ink)
{
    if ((unsigned)x >= (unsigned)page->width || (unsigned)y >= (unsigned)page->height) {
        return;
    }
    uint8_t mask = 0x80 >> (x % 8);
    uint8_t *byte = &page->bits[y * ((page->width + 7) / 8) + x / 8];
    *byte = ink == PAINT_BLACK ? *byte | mask : *byte & ~mask;
}
