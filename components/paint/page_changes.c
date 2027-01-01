// SPDX-License-Identifier: MPL-2.0
#include "page_changes.h"

#include <string.h>

#define TILE_BYTES (PAGE_TILE / 8)

static bool overlap(rect_t a, rect_t b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static rect_t join(rect_t a, rect_t b)
{
    int x = a.x < b.x ? a.x : b.x, y = a.y < b.y ? a.y : b.y;
    int right = a.x + a.w > b.x + b.w ? a.x + a.w : b.x + b.w;
    int bottom = a.y + a.h > b.y + b.h ? a.y + a.h : b.y + b.h;
    return (rect_t){x, y, right - x, bottom - y};
}

static bool tile_differs(const page_t *before, const page_t *after, int column, int row)
{
    int row_bytes = PAGE_BYTES(after->width, 1), from = column * TILE_BYTES;
    int size = row_bytes - from < TILE_BYTES ? row_bytes - from : TILE_BYTES;
    for (int y = row * PAGE_TILE; y < (row + 1) * PAGE_TILE && y < after->height; y++) {
        if (memcmp(before->bits + y * row_bytes + from, after->bits + y * row_bytes + from, size)) {
            return true;
        }
    }
    return false;
}

// Ajoute une zone. Celles qui la touchent se réunissent à elle. S'il n'y a plus de place, elle se joint à la dernière.
static int add(rect_t *zones, int count, rect_t zone)
{
    for (int i = 0; i < count; i++) {
        rect_t wider = {zones[i].x - 1, zones[i].y - 1, zones[i].w + 2, zones[i].h + 2};
        if (overlap(wider, zone) || count == PAGE_CHANGES_MAX) {
            zone = join(zones[i], zone);
            zones[i] = zones[--count];
            i = -1; // Plus grande, elle peut en toucher d'autres.
        }
    }
    zones[count++] = zone;
    return count;
}

int page_changes(const page_t *before, const page_t *after, rect_t zones[PAGE_CHANGES_MAX])
{
    int count = 0;
    for (int row = 0; row * PAGE_TILE < after->height; row++) {
        for (int column = 0; column * PAGE_TILE < after->width; column++) {
            if (tile_differs(before, after, column, row)) {
                int x = column * PAGE_TILE, y = row * PAGE_TILE;
                int width = after->width - x < PAGE_TILE ? after->width - x : PAGE_TILE;
                int height = after->height - y < PAGE_TILE ? after->height - y : PAGE_TILE;
                count = add(zones, count, (rect_t){x, y, width, height});
            }
        }
    }
    return count;
}
