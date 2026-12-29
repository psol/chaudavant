// SPDX-License-Identifier: MPL-2.0
#include "paint.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define ROW_BYTES (EPD_WIDTH / 8)
#define PAGE_BYTES (EPD_HEIGHT * ROW_BYTES)
#define FAST EPD_MODE_6  // A2 : noir et blanc, 140 ms.
#define CLEAN EPD_MODE_GC16
#define ZONE_COUNT 6
#define ZONE_GAP 12  // Lignes inchangées qui séparent deux zones.

static uint8_t *page;    // Ce qu'on dessine.
static uint8_t *screen;  // Ce que l'écran montre.
static turn_t turn;
// Passage de la page à l'écran : X = left_x + xx * x + xy * y, et de même pour Y.
static int left_x, xx, xy, top_y, yx, yy;

static epd_rect_t dirty[ZONE_COUNT];
static int dirty_count;

bool paint_init(void)
{
    page = page ? page : malloc(PAGE_BYTES);
    screen = screen ? screen : malloc(PAGE_BYTES);
    return page && screen;
}

void paint_turn(turn_t new_turn)
{
    turn = new_turn;
    bool flipped = turn == TURN_PORTRAIT_FLIPPED || turn == TURN_LANDSCAPE_FLIPPED;
    int sign = flipped ? -1 : 1;
    xx = xy = yx = yy = 0;
    if (turn == TURN_PORTRAIT || turn == TURN_PORTRAIT_FLIPPED) {
        xy = sign;
        yx = -sign;
        left_x = flipped ? EPD_WIDTH - 1 : 0;
        top_y = flipped ? 0 : EPD_HEIGHT - 1;
    } else {
        xx = yy = sign;
        left_x = flipped ? EPD_WIDTH - 1 : 0;
        top_y = flipped ? EPD_HEIGHT - 1 : 0;
    }
}

int paint_width(void)
{
    return xx ? EPD_WIDTH : EPD_HEIGHT;
}

int paint_height(void)
{
    return xx ? EPD_HEIGHT : EPD_WIDTH;
}

void paint_from_screen(int *x, int *y)
{
    int dx = *x - left_x, dy = *y - top_y;
    *x = xx * dx + yx * dy;
    *y = xy * dx + yy * dy;
}

static inline void set(int x, int y, bool black)
{
    unsigned column = left_x + xx * x + xy * y, row = top_y + yx * x + yy * y;
    if (column >= EPD_WIDTH || row >= EPD_HEIGHT) {
        return;
    }
    uint8_t mask = 0x80 >> (column % 8);
    uint8_t *byte = &page[row * ROW_BYTES + column / 8];
    *byte = black ? *byte | mask : *byte & ~mask;
}

void paint_clear(void)
{
    memset(page, 0, PAGE_BYTES);
}

void paint_fill(epd_rect_t rect, bool black)
{
    for (int y = rect.y; y < rect.y + rect.h; y++) {
        for (int x = rect.x; x < rect.x + rect.w; x++) {
            set(x, y, black);
        }
    }
}

static void fill_rounded(epd_rect_t rect, int radius, bool black)
{
    for (int row = 0; row < rect.h; row++) {
        int from_edge = row < rect.h - 1 - row ? row : rect.h - 1 - row;
        int inset = 0;
        if (from_edge < radius) {
            float up = radius - from_edge - 0.5f;
            inset = lroundf(radius - sqrtf(radius * radius - up * up));
        }
        paint_fill((epd_rect_t){rect.x + inset, rect.y + row, rect.w - 2 * inset, 1}, black);
    }
}

void paint_box(epd_rect_t rect, int radius, int thickness)
{
    fill_rounded(rect, radius, true);
    epd_rect_t inside = {rect.x + thickness, rect.y + thickness, rect.w - 2 * thickness,
                         rect.h - 2 * thickness};
    fill_rounded(inside, radius > thickness ? radius - thickness : 0, false);
}

void paint_solid(epd_rect_t rect, int radius)
{
    fill_rounded(rect, radius, true);
}

void paint_disc(int center_x, int center_y, int radius, bool black)
{
    for (int y = -radius; y <= radius; y++) {
        int half = sqrtf(radius * radius - y * y);
        paint_fill((epd_rect_t){center_x - half, center_y + y, 2 * half + 1, 1}, black);
    }
}

void paint_ring(int center_x, int center_y, int radius, int thickness)
{
    int inner = radius - thickness;
    for (int y = -radius; y <= radius; y++) {
        int half = sqrtf(radius * radius - y * y);
        // Première colonne hors du disque intérieur.
        int hole = abs(y) <= inner ? (int)sqrtf(inner * inner - y * y) + 1 : 0;
        for (int x = hole; x <= half; x++) {
            set(center_x + x, center_y + y, true);
            set(center_x - x, center_y + y, true);
        }
    }
}

void paint_arc(int center_x, int center_y, int inner, int outer, float from, float to, bool black)
{
    const float turn_minutes = 720;
    for (int y = -outer; y <= outer; y++) {
        int half = sqrtf(outer * outer - y * y);
        int hole = abs(y) < inner ? (int)sqrtf(inner * inner - y * y) : 0;
        for (int x = -half; x <= half; x++) {
            if (hole && x > -hole && x < hole) {
                x = hole;
            }
            float minutes = atan2f(x, -y) * turn_minutes / (2 * (float)M_PI) - from;
            minutes -= floorf(minutes / turn_minutes) * turn_minutes;
            if (minutes <= to - from) {
                set(center_x + x, center_y + y, black);
            }
        }
    }
}

void paint_stroke(point_t a, point_t b, point_t c, point_t d, int radius)
{
    int steps = (abs(d.x - a.x) + abs(d.y - a.y) + abs(b.x - a.x) + abs(c.x - d.x) +
                 abs(b.y - a.y) + abs(c.y - d.y)) / 2 + 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps, u = 1 - t;
        float x = u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x;
        float y = u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y;
        for (int row = floorf(y - radius); row <= y + radius; row++) {
            for (int column = floorf(x - radius); column <= x + radius; column++) {
                if (hypotf(column - x, row - y) <= radius) {
                    set(column, row, true);
                }
            }
        }
    }
}

void paint_bits(const uint8_t *bits, int width, int height, int x, int y)
{
    int row_bytes = (width + 7) / 8;
    for (int dy = 0; dy < height; dy++) {
        for (int dx = 0; dx < width; dx++) {
            if (bits[dy * row_bytes + dx / 8] & (0x80 >> (dx % 8))) {
                set(x + dx, y + dy, true);
            }
        }
    }
}

// Texte ----------------------------------------------------------------------------------

// Lit un caractère UTF-8 et avance. Trois octets au plus suffisent ici.
static unsigned next_code(const char **text)
{
    const uint8_t *byte = (const uint8_t *)*text;
    unsigned code = byte[0];
    int size = 1;
    if (code >= 0xe0 && byte[1] && byte[2]) {
        code = (code & 0x0f) << 12 | (byte[1] & 0x3f) << 6 | (byte[2] & 0x3f);
        size = 3;
    } else if (code >= 0xc0 && byte[1]) {
        code = (code & 0x1f) << 6 | (byte[1] & 0x3f);
        size = 2;
    }
    *text += size;
    return code;
}

static const glyph_t *find_glyph(const font_t *font, unsigned code)
{
    int low = 0, high = font->count - 1;
    while (low <= high) {
        int middle = (low + high) / 2;
        if (font->glyphs[middle].code == code) {
            return &font->glyphs[middle];
        }
        if (font->glyphs[middle].code < code) {
            low = middle + 1;
        } else {
            high = middle - 1;
        }
    }
    return NULL;
}

int paint_text_width(const font_t *font, const char *text)
{
    int width = 0;
    while (*text) {
        const glyph_t *glyph = find_glyph(font, next_code(&text));
        width += glyph ? glyph->advance : 0;
    }
    return width;
}

void paint_text(const font_t *font, const char *text, int x, int y, align_t align, bool black)
{
    if (align != ALIGN_LEFT) {
        x -= paint_text_width(font, text) / (align == ALIGN_CENTER ? 2 : 1);
    }
    while (*text) {
        const glyph_t *glyph = find_glyph(font, next_code(&text));
        if (!glyph) {
            continue;
        }
        const uint8_t *bits = font->bits + glyph->offset;
        int row_bytes = (glyph->width + 7) / 8;
        int left = x + glyph->left, top = y + glyph->top - font->cap_top;
        for (int dy = 0; dy < glyph->height; dy++) {
            for (int dx = 0; dx < glyph->width; dx++) {
                if (bits[dy * row_bytes + dx / 8] & (0x80 >> (dx % 8))) {
                    set(left + dx, top + dy, black);
                }
            }
        }
        x += glyph->advance;
    }
}

void paint_label(const font_t *font, const char *text, epd_rect_t rect, bool black)
{
    paint_text(font, text, rect.x + rect.w / 2, rect.y + (rect.h - font->cap_height) / 2,
               ALIGN_CENTER, black);
}

// Envoi à l'écran ------------------------------------------------------------------------

static uint8_t shade(int x, int y, const void *context)
{
    return page[y * ROW_BYTES + x / 8] & (0x80 >> (x % 8)) ? EPD_BLACK : EPD_WHITE;
}

static bool send(epd_rect_t rect, epd_mode_t mode)
{
    return epd_load(rect, shade, NULL) && epd_start(rect, mode);
}

// Cherche les zones changées : des bandes de lignes séparées, donc sans recouvrement.
static int find_changes(epd_rect_t *zones)
{
    int count = 0, last = -ZONE_GAP - 1;
    for (int y = 0; y < EPD_HEIGHT; y++) {
        const uint8_t *new_row = page + y * ROW_BYTES, *old_row = screen + y * ROW_BYTES;
        if (!memcmp(new_row, old_row, ROW_BYTES)) {
            continue;
        }
        int left = 0, right = ROW_BYTES - 1;
        while (new_row[left] == old_row[left]) {
            left++;
        }
        while (new_row[right] == old_row[right]) {
            right--;
        }
        epd_rect_t row = {left * 8, y, (right - left + 1) * 8, 1};
        if (!count || (y - last > ZONE_GAP && count < ZONE_COUNT)) {
            zones[count++] = row;
        } else {
            zones[count - 1] = epd_union(zones[count - 1], row);
        }
        last = y;
    }
    return count;
}

// Deux zones à nettoyer ne doivent pas se recouvrir : on les réunit.
static void add_dirty(epd_rect_t zone)
{
    for (int i = 0; i < dirty_count; i++) {
        if (epd_overlap(dirty[i], zone) || dirty_count == ZONE_COUNT) {
            zone = epd_union(dirty[i], zone);
            dirty[i] = dirty[--dirty_count];
            i = -1;
        }
    }
    dirty[dirty_count++] = zone;
}

bool paint_flush(void)
{
    epd_rect_t zones[ZONE_COUNT];
    int count = find_changes(zones);
    for (int i = 0; i < count; i++) {
        if (!send(zones[i], FAST)) {
            return false;
        }
        add_dirty(zones[i]);
    }
    memcpy(screen, page, PAGE_BYTES);
    return true;
}

bool paint_clean(void)
{
    for (int i = 0; i < dirty_count; i++) {
        if (!send(dirty[i], CLEAN)) {
            return false;
        }
    }
    dirty_count = 0;
    return true;
}

bool paint_clean_all(void)
{
    memcpy(screen, page, PAGE_BYTES);
    dirty_count = 0;
    return send((epd_rect_t){0, 0, EPD_WIDTH, EPD_HEIGHT}, CLEAN);
}
