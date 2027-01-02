// SPDX-License-Identifier: MPL-2.0
#include "paint.h"

#include <math.h>
#include <string.h>

#include "pixel.h"

#define TURN (2 * (float)M_PI)

void paint_clear(page_t *page)
{
    memset(page->bits, 0, PAGE_BYTES(page->width, page->height));
}

bool paint_is_black(const page_t *page, int x, int y)
{
    if (x < 0 || y < 0 || x >= page->width || y >= page->height) {
        return false;
    }
    return page->bits[y * PAGE_BYTES(page->width, 1) + x / 8] & (0x80 >> (x % 8));
}

static int larger(int a, int b)
{
    return a > b ? a : b;
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

void paint_rect(page_t *page, rect_t rect, ink_t ink)
{
    int right = smaller(rect.x + rect.w, page->width), bottom = smaller(rect.y + rect.h, page->height);
    for (int y = larger(rect.y, 0); y < bottom; y++) {
        for (int x = larger(rect.x, 0); x < right; x++) {
            set_pixel(page, x, y, ink);
        }
    }
}

void paint_rounded(page_t *page, rect_t rect, int radius, ink_t ink)
{
    for (int row = 0; row < rect.h; row++) {
        int from_edge = smaller(row, rect.h - 1 - row), inset = 0;
        if (from_edge < radius) {
            float up = radius - from_edge - 0.5f;
            inset = lroundf(radius - sqrtf(radius * radius - up * up));
        }
        paint_rect(page, (rect_t){rect.x + inset, rect.y + row, rect.w - 2 * inset, 1}, ink);
    }
}

void paint_box(page_t *page, rect_t rect, int radius, int thickness)
{
    paint_rounded(page, rect, radius, PAINT_BLACK);
    rect_t inside = {rect.x + thickness, rect.y + thickness, rect.w - 2 * thickness, rect.h - 2 * thickness};
    paint_rounded(page, inside, larger(radius - thickness, 0), PAINT_WHITE);
}

void paint_sector(page_t *page, point_t center, sector_t sector, ink_t ink)
{
    if (sector.to <= sector.from) {
        return;
    }
    // Un produit vectoriel par bord dit de quel côté est un point : bien plus rapide qu'un angle par pixel.
    float from_x = sinf(sector.from), from_y = -cosf(sector.from);
    float to_x = sinf(sector.to), to_y = -cosf(sector.to);
    bool wide = sector.to - sector.from > TURN / 2, whole = sector.to - sector.from >= TURN;
    float inner = sector.inner * sector.inner, outer = sector.outer * sector.outer;
    int top = larger(floorf(center.y - sector.outer), 0);
    int bottom = smaller(ceilf(center.y + sector.outer), page->height - 1);
    for (int y = top; y <= bottom; y++) {
        float dy = y - center.y;
        if (dy * dy > outer) {
            continue;
        }
        float half = sqrtf(outer - dy * dy);
        int right = smaller(floorf(center.x + half), page->width - 1);
        // Le trou du milieu se saute d'un coup.
        float hole = dy * dy < inner ? sqrtf(inner - dy * dy) : 0;
        int after_hole = ceilf(center.x + hole);
        for (int x = larger(ceilf(center.x - half), 0); x <= right; x++) {
            if (x > center.x - hole && x < after_hole) {
                x = after_hole;
                if (x > right) {
                    break;
                }
            }
            float dx = x - center.x;
            bool after = from_x * dy - from_y * dx >= 0, before = to_x * dy - to_y * dx <= 0;
            if (whole || (wide ? after || before : after && before)) {
                set_pixel(page, x, y, ink);
            }
        }
    }
}

void paint_ring(page_t *page, point_t center, float radius, float thickness)
{
    paint_sector(page, center, (sector_t){radius - thickness, radius, 0, TURN}, PAINT_BLACK);
}

void paint_fade(page_t *page, rect_t rect)
{
    for (int y = larger(rect.y, 0); y < smaller(rect.y + rect.h, page->height); y++) {
        for (int x = larger(rect.x, 0); x < smaller(rect.x + rect.w, page->width); x++) {
            if ((x + y) % 2) {
                set_pixel(page, x, y, PAINT_WHITE);
            }
        }
    }
}

void paint_image(page_t *page, const uint8_t *bits, int width, int height, int x, int y)
{
    for (int dy = 0; dy < height; dy++) {
        for (int dx = 0; dx < width; dx++) {
            if (bits[dy * ((width + 7) / 8) + dx / 8] & (0x80 >> (dx % 8))) {
                set_pixel(page, x + dx, y + dy, PAINT_BLACK);
            }
        }
    }
}
