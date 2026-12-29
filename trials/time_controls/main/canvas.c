// SPDX-License-Identifier: MPL-2.0
#include "canvas.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "text.h"

static uint8_t bits[EPD_HEIGHT][EPD_WIDTH / 8];

static void set(int x, int y, bool black)
{
    if (x < 0 || y < 0 || x >= EPD_WIDTH || y >= EPD_HEIGHT) {
        return;
    }
    uint8_t mask = 0x80 >> (x % 8);
    bits[y][x / 8] = black ? bits[y][x / 8] | mask : bits[y][x / 8] & ~mask;
}

void canvas_fill(epd_rect_t rect, bool black)
{
    for (int y = rect.y; y < rect.y + rect.h; y++) {
        for (int x = rect.x; x < rect.x + rect.w; x++) {
            set(x, y, black);
        }
    }
}

void canvas_frame(epd_rect_t rect, int thickness)
{
    int right = rect.x + rect.w - thickness, bottom = rect.y + rect.h - thickness;
    canvas_fill((epd_rect_t){rect.x, rect.y, rect.w, thickness}, true);
    canvas_fill((epd_rect_t){rect.x, bottom, rect.w, thickness}, true);
    canvas_fill((epd_rect_t){rect.x, rect.y, thickness, rect.h}, true);
    canvas_fill((epd_rect_t){right, rect.y, thickness, rect.h}, true);
}

void canvas_invert(epd_rect_t rect)
{
    for (int y = rect.y; y < rect.y + rect.h; y++) {
        for (int x = rect.x; x < rect.x + rect.w; x++) {
            bits[y][x / 8] ^= 0x80 >> (x % 8);
        }
    }
}

void canvas_ring(int center_x, int center_y, int radius, int thickness)
{
    int inner = radius - thickness;
    for (int y = -radius; y <= radius; y++) {
        for (int x = -radius; x <= radius; x++) {
            int square = x * x + y * y;
            if (square <= radius * radius && square > inner * inner) {
                set(center_x + x, center_y + y, true);
            }
        }
    }
}

// Un disque gardé en mémoire, pour le reposer d'un coup.
static uint8_t disc[2 * CANVAS_DISC_RADIUS + 1][(2 * CANVAS_DISC_RADIUS + 8) / 8];

static int half_chord(int y)
{
    return sqrtf(CANVAS_DISC_RADIUS * CANVAS_DISC_RADIUS - y * y);
}

void canvas_keep_disc(int center_x, int center_y)
{
    const int radius = CANVAS_DISC_RADIUS;
    memset(disc, 0, sizeof(disc));
    for (int y = -radius; y <= radius; y++) {
        for (int x = -half_chord(y); x <= half_chord(y); x++) {
            int column = center_x + x;
            if (center_y + y >= 0 && center_y + y < EPD_HEIGHT && column >= 0 &&
                column < EPD_WIDTH && bits[center_y + y][column / 8] & (0x80 >> (column % 8))) {
                disc[y + radius][(x + radius) / 8] |= 0x80 >> ((x + radius) % 8);
            }
        }
    }
}

void canvas_paste_disc(int center_x, int center_y)
{
    const int radius = CANVAS_DISC_RADIUS;
    for (int y = -radius; y <= radius; y++) {
        const uint8_t *row = disc[y + radius];
        int half = half_chord(y);
        for (int x = -half; x <= half; x++) {
            set(center_x + x, center_y + y,
                row[(x + radius) / 8] & (0x80 >> ((x + radius) % 8)));
        }
    }
}

epd_rect_t canvas_invert_sector(int center_x, int center_y, int inner, int outer, int sector)
{
    // Deux demi-plans suffisent, sans calculer d'angle : le cadran doit s'ouvrir vite.
    float first = ((sector + 11) % 12 + 0.5f) * (float)M_PI / 6;
    float last = (sector + 0.5f) * (float)M_PI / 6;
    float first_x = sinf(first), first_y = -cosf(first), last_x = sinf(last), last_y = -cosf(last);
    int left = outer, top = outer, right = -outer, bottom = -outer;
    // On ne parcourt que les alentours du secteur : 0,26 est le sinus de sa demi-ouverture.
    int middle_x = lroundf(outer * sinf(sector * (float)M_PI / 6));
    int middle_y = lroundf(-outer * cosf(sector * (float)M_PI / 6));
    int low_x = fmaxf(-outer, fminf(middle_x, 0) - outer * 0.26f - 1);
    int high_x = fminf(outer, fmaxf(middle_x, 0) + outer * 0.26f + 1);
    int low_y = fmaxf(-outer, fminf(middle_y, 0) - outer * 0.26f - 1);
    int high_y = fminf(outer, fmaxf(middle_y, 0) + outer * 0.26f + 1);
    for (int y = low_y; y <= high_y; y++) {
        for (int x = low_x; x <= high_x; x++) {
            int square = x * x + y * y;
            if (square > outer * outer || square <= inner * inner ||
                first_x * y - first_y * x < 0 || last_x * y - last_y * x >= 0) {
                continue;
            }
            bits[center_y + y][(center_x + x) / 8] ^= 0x80 >> ((center_x + x) % 8);
            left = x < left ? x : left;
            right = x > right ? x : right;
            top = y < top ? y : top;
            bottom = y > bottom ? y : bottom;
        }
    }
    // Élargie à 4 pixels, comme le fait canvas_show : deux zones voisines se comparent bien.
    left = (center_x + left) & ~3;
    right = (center_x + right + 4) & ~3;
    return (epd_rect_t){left, center_y + top, right - left, bottom - top + 1};
}

void canvas_turn_arrow(int center_x, int center_y, int radius)
{
    canvas_ring(center_x, center_y, radius, 4);
    // On ouvre le cercle en haut à droite, puis on pose la pointe au bout, vers le bas.
    canvas_fill((epd_rect_t){center_x + 1, center_y - radius, radius, radius}, false);
    int tip_x = center_x + radius - 2;
    for (int row = 0; row < 11; row++) {
        canvas_fill((epd_rect_t){tip_x - 10 + row, center_y - 10 + row, 21 - 2 * row, 1}, true);
    }
}

int canvas_text_width(const char *text, int scale)
{
    return (strlen(text) * TEXT_CELL_WIDTH - 1) * scale;
}

void canvas_text(const char *text, int x, int y, int scale)
{
    int width = canvas_text_width(text, scale);
    for (int dy = 0; dy < TEXT_CELL_HEIGHT * scale; dy++) {
        for (int dx = 0; dx < width; dx++) {
            if (text_ink(text, scale, dx, dy)) {
                set(x + dx, y + dy, true);
            }
        }
    }
    for (int i = 0; text[i]; i++) {
        if (text[i] == ':') {
            int left = x + (i * TEXT_CELL_WIDTH + 2) * scale;
            canvas_fill((epd_rect_t){left, y + 2 * scale, scale, scale}, true);
            canvas_fill((epd_rect_t){left, y + 4 * scale, scale, scale}, true);
        }
    }
}

static uint8_t shade(int x, int y, const void *context)
{
    return bits[y][x / 8] & (0x80 >> (x % 8)) ? EPD_BLACK : EPD_WHITE;
}

bool canvas_show(epd_rect_t rect, epd_mode_t mode)
{
    int right = (rect.x + rect.w + 3) & ~3;
    rect.x &= ~3;
    rect.w = right - rect.x;
    return epd_load(rect, shade, NULL) && epd_start(rect, mode);
}
