// SPDX-License-Identifier: MPL-2.0
#include <math.h>
#include <stddef.h>

#include "pixel.h"

// Lit un caractère UTF-8 et avance. Un octet qui n'a pas de sens compte pour un caractère inconnu, 0xfffd.
static unsigned next_code(const char **text)
{
    const uint8_t *byte = (const uint8_t *)*text;
    int size = byte[0] < 0x80 ? 1 : byte[0] >= 0xf0 ? 4 : byte[0] >= 0xe0 ? 3 : byte[0] >= 0xc0 ? 2 : 0;
    unsigned code = size == 1 ? byte[0] : byte[0] & (0x7f >> size);
    for (int i = 1; i < size; i++) {
        if ((byte[i] & 0xc0) != 0x80) {
            size = 0; // Coupé trop tôt : ne lit jamais après la fin du texte.
        } else {
            code = code << 6 | (byte[i] & 0x3f);
        }
    }
    *text += size ? size : 1;
    return size ? code : 0xfffd;
}

static const glyph_t *find_glyph(const font_t *font, unsigned code)
{
    int low = 0, high = font->count - 1;
    while (low <= high) {
        int middle = (low + high) / 2;
        const glyph_t *glyph = &font->glyphs[middle];
        if (glyph->code == code) {
            return glyph;
        }
        if (glyph->code < code) {
            low = middle + 1;
        } else {
            high = middle - 1;
        }
    }
    return NULL;
}

bool font_has(const font_t *font, const char *text)
{
    while (*text) {
        if (!find_glyph(font, next_code(&text))) {
            return false;
        }
    }
    return true;
}

// Un point noir du caractère, en pixels du dessin d'origine.
static inline bool glyph_is_black(const font_t *font, const glyph_t *glyph, int x, int y)
{
    if (x < 0 || y < 0 || x >= glyph->width || y >= glyph->height) {
        return false;
    }
    return font->bits[glyph->offset + y * ((glyph->width + 7) / 8) + x / 8] & (0x80 >> (x % 8));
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

void paint_text(page_t *page, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink)
{
    if (align != ALIGN_LEFT) {
        x -= paint_text_width(font, text) / (align == ALIGN_CENTER ? 2 : 1);
    }
    while (*text) {
        const glyph_t *glyph = find_glyph(font, next_code(&text));
        if (!glyph) {
            continue;
        }
        int left = x + glyph->left, top = y + glyph->top - font->cap_top;
        for (int dy = 0; dy < glyph->height; dy++) {
            for (int dx = 0; dx < glyph->width; dx++) {
                if (glyph_is_black(font, glyph, dx, dy)) {
                    set_pixel(page, left + dx, top + dy, ink);
                }
            }
        }
        x += glyph->advance;
    }
}

// Dessine un caractère réduit et tourné. `origin` est la place, dans la page, du coin du caractère. `right` est la
// direction de l'écriture, de longueur 1. Un pixel est noir si cinq de ses neuf points le sont.
static void paint_turned(page_t *page, const font_t *font, const glyph_t *glyph, point_t origin, point_t right,
                         float scale, ink_t ink)
{
    float left_edge = INFINITY, top_edge = INFINITY, right_edge = -INFINITY, bottom_edge = -INFINITY;
    for (int corner = 0; corner < 4; corner++) {
        float x = (corner & 1 ? glyph->width : 0) * scale, y = (corner & 2 ? glyph->height : 0) * scale;
        float page_x = origin.x + x * right.x - y * right.y, page_y = origin.y + x * right.y + y * right.x;
        left_edge = fminf(left_edge, page_x);
        right_edge = fmaxf(right_edge, page_x);
        top_edge = fminf(top_edge, page_y);
        bottom_edge = fmaxf(bottom_edge, page_y);
    }
    // Virgule fixe, 16 bits après la virgule : passer d'un point au suivant ne coûte que deux additions. En virgule
    // flottante, l'écran répondait trop lentement au doigt, voir specs/design.md.
    const float fixed = 65536;
    int step_x = lroundf(right.x / scale * fixed / 3), step_y = lroundf(right.y / scale * fixed / 3);
    int first_x = floorf(left_edge), first_y = floorf(top_edge), last_x = ceilf(right_edge),
        last_y = ceilf(bottom_edge);
    float dx = first_x + 1 / 6.0f - origin.x, dy = first_y + 1 / 6.0f - origin.y;
    int row_x = lroundf((dx * right.x + dy * right.y) / scale * fixed);
    int row_y = lroundf((dy * right.x - dx * right.y) / scale * fixed);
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
                set_pixel(page, x, y, ink);
            }
        }
    }
}

float paint_text_arc_angle(const font_t *font, const char *text, arc_line_t line)
{
    return paint_text_width(font, text) * line.scale / line.radius;
}

void paint_text_arc(page_t *page, const font_t *font, const char *text, arc_line_t line, align_t align, ink_t ink)
{
    // Au-dessus du cercle, on écrit dans le sens des aiguilles d'une montre. Au-dessous, dans l'autre.
    int way = line.below ? -1 : 1;
    float length = paint_text_width(font, text) * line.scale;
    float along = align == ALIGN_LEFT ? 0 : align == ALIGN_CENTER ? -length / 2 : -length;
    while (*text) {
        const glyph_t *glyph = find_glyph(font, next_code(&text));
        if (!glyph) {
            continue;
        }
        // Chaque caractère est droit, et tangent au cercle en son milieu.
        float advance = glyph->advance * line.scale;
        float angle = line.angle + way * (along + advance / 2) / line.radius;
        point_t right = {way * cosf(angle), way * sinf(angle)};
        float x = glyph->left * line.scale - advance / 2;
        float y = (glyph->top - font->cap_top - font->cap_height / 2.0f) * line.scale;
        point_t origin = {line.center.x + line.radius * sinf(angle) + x * right.x - y * right.y,
                          line.center.y - line.radius * cosf(angle) + x * right.y + y * right.x};
        paint_turned(page, font, glyph, origin, right, line.scale, ink);
        along += advance;
    }
}
