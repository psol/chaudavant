// SPDX-License-Identifier: MPL-2.0
// Le dessin du cadran : trois cercles de douze chiffres. Une case choisie a la forme d'une plage de l'anneau.
#include <math.h>
#include <stdio.h>

#include "dial.h"
#include "dial_layout.h"

#define SECTOR ((float)M_PI / 6)
#define CELL (DIAL_CELL_DEGREES * (float)M_PI / 180) // Demi-largeur.
#define CELL_COUNT 36
#define MINUTE_CELLS 24 // La première case des minutes.

typedef struct {
    int inner, outer;
    int first, step;
    const char *format;
    ink_t background;
} circle_t;

static const circle_t CIRCLES[] = {
    {DIAL_MORNING_INNER, DIAL_MORNING_OUTER, 0, 1, "%d", PAINT_WHITE},
    {DIAL_AFTERNOON_INNER, DIAL_AFTERNOON_OUTER, 12, 1, "%d", PAINT_WHITE},
    {DIAL_MINUTES_INNER, DIAL_MINUTES_OUTER, 0, SLOT_STEP, "%02d", PAINT_DOTS},
};

// Le blanc autour des chiffres, arrondi à la grille des points pour n'en couper aucun.
static void clear_halo(page_t *page, const char *text, int x, int y)
{
    const int step = PAINT_DOTS_STEP;
    int half = paint_text_width(&font_small, text) / 2 + DIAL_HALO;
    int left = (x - half) / step * step, right = (x + half + step - 1) / step * step;
    int top = (y - DIAL_HALO) / step * step, bottom = (y + font_small.cap_height + DIAL_HALO + step - 1) / step * step;
    paint_rect(page, (rect_t){left, top, right - left, bottom - top}, PAINT_WHITE);
}

// Une case, avec son fond. Les heures de 0 à 23, puis les minutes.
static void draw_cell(const dial_t *dial, page_t *page, int cell, bool chosen)
{
    const circle_t *circle = &CIRCLES[cell / 12];
    int rank = cell % 12;
    float angle = rank * SECTOR, radius = (circle->inner + circle->outer) / 2.0f;
    paint_sector(page, dial->center, (sector_t){circle->inner, circle->outer, angle - CELL, angle + CELL},
                 chosen ? PAINT_BLACK : circle->background);
    char text[16];
    snprintf(text, sizeof(text), circle->format, circle->first + rank * circle->step);
    int x = lroundf(dial->center.x + radius * sinf(angle));
    int y = lroundf(dial->center.y - radius * cosf(angle)) - font_small.cap_height / 2;
    if (!chosen && circle->background == PAINT_DOTS) {
        clear_halo(page, text, x, y);
    }
    paint_text(page, &font_small, text, x, y, ALIGN_CENTER, chosen ? PAINT_WHITE : PAINT_BLACK);
}

static bool is_chosen(int cell, int minute)
{
    return minute != MINUTE_NONE && (cell == minute / 60 || cell == MINUTE_CELLS + minute % 60 / SLOT_STEP);
}

// Ce qui ne change pas avec l'heure.
static void draw_background(const dial_t *dial, page_t *page)
{
    paint_sector(page, dial->center, (sector_t){0, DIAL_BACKGROUND, 0, 2 * (float)M_PI}, PAINT_WHITE);
    paint_sector(page, dial->center, (sector_t){DIAL_MINUTES_INNER, DIAL_MINUTES_OUTER, 0, 2 * (float)M_PI}, PAINT_DOTS);
    paint_ring(page, dial->center, DIAL_LINE + DIAL_LINE_THICKNESS / 2.0f, DIAL_LINE_THICKNESS);
    paint_text(page, &font_medium, dial->end ? "Fin" : "Début", dial->center.x,
               dial->center.y + (dial->end ? DIAL_END_Y : DIAL_START_Y), ALIGN_CENTER, PAINT_BLACK);
    paint_text(page, &font_small, dial->name, dial->center.x, dial->center.y + DIAL_NAME_Y, ALIGN_CENTER, PAINT_BLACK);
}

bool dial_draw(dial_t *dial, page_t *page, int minute)
{
    int before = dial->drawn;
    dial->drawn = dial->kept = dial->aimed = minute;
    if (minute == before) {
        return false;
    }
    if (before == MINUTE_NONE) {
        draw_background(dial, page);
    }
    for (int cell = 0; cell < CELL_COUNT; cell++) {
        if (before == MINUTE_NONE || is_chosen(cell, before) != is_chosen(cell, minute)) {
            draw_cell(dial, page, cell, is_chosen(cell, minute));
        }
    }
    return true;
}
