// SPDX-License-Identifier: MPL-2.0
// Le centre de l'anneau : l'heure, la prise ou le logo.
#include <math.h>
#include <stdio.h>

#include "layout.h"
#include "logo.h"
#include "zones.h"

// Dans le style du nom du logo : chaque caractère est plus gras que le précédent. Le zéro devant, comme dans 07:30,
// garde les cinq graisses.
static void draw_hour(page_t *page, int center_y, int minute)
{
    char time[16];
    snprintf(time, sizeof(time), "%02d:%02d", minute / 60, minute % 60);
    int width = 0;
    for (int i = 0; i < CLOCK_FONTS; i++) {
        width += paint_text_width(&font_clock[i], (char[]){time[i], 0});
    }
    for (int i = 0, x = RING_X - width / 2; i < CLOCK_FONTS; i++) {
        const font_t *font = &font_clock[i];
        char text[] = {time[i], 0};
        paint_text(page, font, text, x, center_y - font->cap_height / 2, ALIGN_LEFT, PAINT_BLACK);
        x += paint_text_width(font, text);
    }
}

static void draw_disc(page_t *page, float x, float y, float radius, ink_t ink)
{
    paint_sector(page, (point_t){x, y}, (sector_t){0, radius, 0, 2 * (float)M_PI}, ink);
}

// Blanche, d'un trait de 4 : la branche courte descend, la longue remonte.
static void draw_check_mark(page_t *page, int x, int y)
{
    for (int i = 0; i < 24; i++) {
        int dx = i * 3 / 4 - 9, dy = i < 9 ? i * 3 / 4 : 6 - (i - 9) * 3 / 4;
        paint_rect(page, (rect_t){x + dx - 1, y + dy - 1, 4, 4}, PAINT_WHITE);
    }
}

static void draw_dots(page_t *page, int x, int y)
{
    for (int i = -1; i <= 1; i++) {
        draw_disc(page, x + i * SIGN_DOT_STEP, y, SIGN_DOT_RADIUS, PAINT_WHITE);
    }
}

// Deux flèches qui tournent dans le sens des aiguilles d'une montre. La pointe est faite d'arcs de plus en plus étroits.
static void draw_arrows(page_t *page, int x, int y)
{
    enum { STEPS = 16 };
    const float DEGREE = (float)M_PI / 180;
    for (int half = 0; half < 2; half++) {
        float from = (half * 180 - 85) * DEGREE, head = from + 115 * DEGREE, step = 40 * DEGREE / STEPS;
        const float middle = SIGN_ARROW_RADIUS, stroke = SIGN_ARROW_STROKE / 2;
        paint_sector(page, (point_t){x, y}, (sector_t){middle - stroke, middle + stroke, from, head}, PAINT_WHITE);
        for (int i = 0; i < STEPS; i++) {
            float side = SIGN_ARROW_HEAD / 2.0f * (STEPS - i) / STEPS, start = head + i * step;
            paint_sector(page, (point_t){x, y}, (sector_t){middle - side, middle + side, start, start + step}, PAINT_WHITE);
        }
    }
}

static void draw_plug(page_t *page, int center_y, center_t sign, center_text_t text)
{
    static const char *const TEXTS[] = {
        [CENTER_TEXT_MODIFIED] = "Modifié",      [CENTER_TEXT_SYNCING] = "Synchronisation",
        [CENTER_TEXT_SAVED] = "Enregistré",      [CENTER_TEXT_ANSWERS] = "La prise répond",
        [CENTER_TEXT_PLUG_ON] = "Prise allumée", [CENTER_TEXT_PLUG_OFF] = "Prise éteinte",
    };
    const int plug_y = center_y - PLUG_RISE;
    const int face_x = RING_X - PLUG_FACE_X, sign_x = RING_X + SIGN_X, sign_y = plug_y + SIGN_Y;
    paint_box(page, (rect_t){RING_X - PLUG_LEFT, plug_y - PLUG_TOP, PLUG_SIZE, PLUG_SIZE}, PLUG_CORNER, PLUG_STROKE);
    paint_ring(page, (point_t){face_x, plug_y}, PLUG_FACE_RADIUS, PLUG_STROKE);
    draw_disc(page, face_x - PLUG_HOLE_X, plug_y + PLUG_HOLE_Y, PLUG_HOLE_RADIUS, PAINT_BLACK);
    draw_disc(page, face_x + PLUG_HOLE_X, plug_y + PLUG_HOLE_Y, PLUG_HOLE_RADIUS, PAINT_BLACK);
    draw_disc(page, sign_x, sign_y, SIGN_RADIUS + SIGN_GAP, PAINT_WHITE);
    draw_disc(page, sign_x, sign_y, SIGN_RADIUS, PAINT_BLACK);
    if (sign == CENTER_PLUG_CHECKED) {
        draw_check_mark(page, sign_x, sign_y);
    } else if (sign == CENTER_PLUG_SYNCING) {
        draw_arrows(page, sign_x, sign_y);
    } else {
        draw_dots(page, sign_x, sign_y);
    }
    paint_text(page, &font_medium, TEXTS[text], RING_X, center_y + CENTER_TEXT_GAP, ALIGN_CENTER, PAINT_BLACK);
}

void draw_center(const view_t *view, page_t *page, int center_y)
{
    switch (view->center) {
    case CENTER_LOGO:
        paint_image(page, logo_bits, LOGO_WIDTH, LOGO_HEIGHT, RING_X - LOGO_MIDDLE_X, center_y - LOGO_MIDDLE_Y);
        break;
    case CENTER_NOTHING:
        break;
    case CENTER_PLUG_WAITING:
    case CENTER_PLUG_SYNCING:
    case CENTER_PLUG_CHECKED:
        draw_plug(page, center_y, view->center, view->center_text);
        break;
    // Pas encore dessinés : le chat « Problème » et « non vérifiée », dans le ticket #38.
    case CENTER_PROBLEM:
    case CENTER_HOUR_UNVERIFIED:
    case CENTER_HOUR:
        draw_hour(page, center_y, view->minute);
        break;
    }
}
