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
    // Un produit vectoriel par bord dit de quel côté est un point : bien plus rapide qu'un angle par pixel.
    const float radians = 2 * (float)M_PI / 720;
    float from_x = sinf(from * radians), from_y = -cosf(from * radians);
    float to_x = sinf(to * radians), to_y = -cosf(to * radians);
    bool wide = to - from > 360, whole = to - from >= 720;
    // Un grand cercle sort de la page : on ne calcule que ce qui se voit.
    int top = -outer > -center_y ? -outer : -center_y;
    int bottom = outer < paint_height() - 1 - center_y ? outer : paint_height() - 1 - center_y;
    for (int y = top; y <= bottom; y++) {
        int half = sqrtf(outer * outer - y * y);
        int hole = abs(y) < inner ? (int)sqrtf(inner * inner - y * y) : 0;
        int right = half < paint_width() - 1 - center_x ? half : paint_width() - 1 - center_x;
        for (int x = -half > -center_x ? -half : -center_x; x <= right; x++) {
            if (hole && x > -hole && x < hole) {
                x = hole;
            }
            bool after = from_x * y - from_y * x >= 0, before = to_x * y - to_y * x <= 0;
            if (whole || (wide ? after || before : after && before)) {
                set(center_x + x, center_y + y, black);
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

// Un point noir du caractère, en pixels du dessin d'origine.
static inline bool glyph_is_black(const font_t *font, const glyph_t *glyph, int x, int y)
{
    if (x < 0 || y < 0 || x >= glyph->width || y >= glyph->height) {
        return false;
    }
    int row_bytes = (glyph->width + 7) / 8;
    return font->bits[glyph->offset + y * row_bytes + x / 8] & (0x80 >> (x % 8));
}

// Dessine un caractère réduit et tourné. Le point (origin_x, origin_y) de la page correspond au point (0, 0) du
// caractère. (right_x, right_y) est la direction de l'écriture. Chaque pixel compte neuf points du dessin.
static void paint_turned(const font_t *font, const glyph_t *glyph, float origin_x, float origin_y,
                         float right_x, float right_y, float scale, bool black)
{
    float left = 1e6f, top = 1e6f, right = -1e6f, bottom = -1e6f;
    for (int corner = 0; corner < 4; corner++) {
        float x = (corner & 1 ? glyph->width : 0) * scale, y = (corner & 2 ? glyph->height : 0) * scale;
        float page_x = origin_x + x * right_x - y * right_y;
        float page_y = origin_y + x * right_y + y * right_x;
        left = fminf(left, page_x);
        right = fmaxf(right, page_x);
        top = fminf(top, page_y);
        bottom = fmaxf(bottom, page_y);
    }
    // Virgule fixe, 16 bits après la virgule : passer d'un point au suivant ne coûte que deux additions.
    int step_x = lroundf(right_x / scale * 65536 / 3), step_y = lroundf(right_y / scale * 65536 / 3);
    int first_x = floorf(left), first_y = floorf(top), last_x = ceilf(right), last_y = ceilf(bottom);
    float dx = first_x + 1 / 6.0f - origin_x, dy = first_y + 1 / 6.0f - origin_y;
    int row_x = lroundf((dx * right_x + dy * right_y) / scale * 65536);
    int row_y = lroundf((dy * right_x - dx * right_y) / scale * 65536);
    for (int y = first_y; y <= last_y; y++, row_x += 3 * step_y, row_y += 3 * step_x) {
        int glyph_x = row_x, glyph_y = row_y;
        for (int x = first_x; x <= last_x; x++, glyph_x += 3 * step_x, glyph_y -= 3 * step_y) {
            int count = 0;
            for (int i = 0; i < 3; i++) {
                for (int j = 0; j < 3; j++) {
                    count += glyph_is_black(font, glyph, (glyph_x + j * step_x + i * step_y) >> 16,
                                            (glyph_y - j * step_y + i * step_x) >> 16);
                }
            }
            if (count >= 5) {
                set(x, y, black);
            }
        }
    }
}

void paint_text_arc(const font_t *font, const char *text, float center_x, float center_y, float radius,
                    float angle, float scale, align_t align, bool black)
{
    float along = align == ALIGN_LEFT ? 0 : -paint_text_width(font, text) * scale;
    along /= align == ALIGN_CENTER ? 2 : 1;
    while (*text) {
        const glyph_t *glyph = find_glyph(font, next_code(&text));
        if (!glyph) {
            continue;
        }
        // Chaque caractère est droit, et tangent au cercle en son milieu.
        float turned = angle + (along + glyph->advance * scale / 2) / radius;
        float right_x = cosf(turned), right_y = -sinf(turned);
        float x = (glyph->left - glyph->advance / 2.0f) * scale;
        float y = (glyph->top - font->cap_top - font->cap_height / 2.0f) * scale;
        paint_turned(font, glyph, center_x + radius * sinf(turned) + x * right_x - y * right_y,
                     center_y + radius * cosf(turned) + x * right_y + y * right_x, right_x, right_y,
                     scale, black);
        along += glyph->advance * scale;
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
