// SPDX-License-Identifier: MPL-2.0
#include "panel_rows.h"

#include <string.h>

// Le panneau est en paysage, la page en portrait : elle y est tournée d'un quart de tour. Une ligne du panneau est une colonne de la
// page, et la première est la colonne de droite.
panel_area_t panel_area(rect_t rect)
{
    int left = rect.y & ~3, right = (rect.y + rect.h + 3) & ~3;
    return (panel_area_t){left, PANEL_HEIGHT - rect.x - rect.w, right - left, rect.w};
}

int panel_rows(const void *context, panel_area_t area, int y, uint8_t *rows)
{
    const page_t *page = context;
    int x = PANEL_HEIGHT - 1 - y, bit = x % 8, left = area.y + area.h - y, count = bit + 1 < left ? bit + 1 : left;
    int page_row = PAGE_BYTES(page->width, 1), panel_row = area.w / 2;
    const uint8_t *byte = page->bits + area.x * page_row + x / 8;
    memset(rows, 0xff, count * panel_row);
    for (int i = 0; i < area.w; i++, byte += page_row) {
        // L'écran est surtout blanc : cet octet est souvent vide.
        for (int row = 0; *byte && row < count; row++) {
            if (*byte & 0x80 >> (bit - row)) {
                rows[row * panel_row + i / 2] &= i % 2 ? 0xf0 : 0x0f;
            }
        }
    }
    return count;
}
