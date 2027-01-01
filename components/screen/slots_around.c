// SPDX-License-Identifier: MPL-2.0
// Les noms et les heures des plages, autour de l'anneau. Les premières sont au-dessus, les suivantes au-dessous.
#include <math.h>
#include <stdio.h>

#include "layout.h"
#include "zones.h"

#define DEGREE ((float)M_PI / 180)

static const point_t CENTER = {RING_X, RING_Y};

// Les mesures qui dépendent du nombre de plages.
typedef struct {
    float line;      // Rayon du trait.
    float line_half; // Demi-longueur du trait.
    float step;      // Angle entre deux plages voisines, en degrés.
    float name_size;
} row_t;

static const row_t FEW = {266, 56, 38, 26}, FIVE = {280, 47, 29, 24};

// Du trait au milieu du nom et au milieu des heures. Au-dessus, le nom s'écarte un peu : le bas du « g » va vers le
// trait, et le souligné de points vers le nom.
typedef struct {
    float name, time;
} gaps_t;

static const gaps_t ABOVE = {27, 67}, BELOW = {25, 57};

// Un endroit autour de l'anneau. Les angles partent du haut ou du bas, et augmentent vers la droite.
typedef struct {
    bool below;
    float angle, step;
    const row_t *row;
    float name, time; // Rayons.
} place_t;

static float from_top(const place_t *place, float angle)
{
    return place->below ? (float)M_PI - angle : angle;
}

static sector_t sector(const place_t *place, float inner, float outer, float left, float right)
{
    float a = from_top(place, left), b = from_top(place, right);
    return (sector_t){inner, outer, fminf(a, b), fmaxf(a, b)};
}

static void draw_text(page_t *page, const place_t *place, const font_t *font, const char *text, float radius, float angle,
                      float scale, align_t align)
{
    arc_line_t line = {CENTER, radius, from_top(place, angle), place->below, scale};
    paint_text_arc(page, font, text, line, align, PAINT_BLACK);
}

static void draw_time(page_t *page, const place_t *place, int minutes, bool is_end, bool dots)
{
    const float scale = (float)ARC_TIME_HEIGHT / ARC_TIME_SIZE;
    char text[16];
    snprintf(text, sizeof(text), "%d:%02d", minutes / 60, minutes % 60);
    float radius = place->time, gap = TIME_GAP / radius;
    float edge = place->angle + (is_end ? gap : -gap);
    draw_text(page, place, &font_arc_time, text, radius, edge, scale, is_end ? ALIGN_LEFT : ALIGN_RIGHT);
    if (!dots) {
        return;
    }
    // Les points sont toujours sous l'heure : du côté de l'anneau si elle est au-dessus.
    float width = paint_text_width(&font_arc_time, text) * scale / radius;
    float left = is_end ? edge : edge - width, line = radius + (place->below ? DOTS_GAP : -DOTS_GAP);
    for (float dot = left + 1 / radius; dot < left + width - 2 / radius; dot += DOTS_STEP / radius) {
        float angle = from_top(place, dot);
        paint_rect(page, (rect_t){lroundf(CENTER.x + line * sinf(angle)) - DOT_SIZE / 2,
                                  lroundf(CENTER.y - line * cosf(angle)) - DOT_SIZE / 2, DOT_SIZE, DOT_SIZE},
                   PAINT_BLACK);
    }
}

static void draw_slot(const view_t *view, page_t *page, targets_t *targets, int slot, const place_t *place)
{
    const slot_t *shown = &view->program.slots[slot];
    bool active = slot_is_active(&view->program, slot, view->shown_day);
    const row_t *row = place->row;
    float angle = place->angle;
    draw_text(page, place, active ? &font_arc_chosen : &font_arc_name, shown->name, place->name, angle,
              row->name_size / ARC_NAME_SIZE, ALIGN_CENTER);
    // Le nom réagit du bord de l'anneau, marge comprise, jusqu'à mi-chemin des heures : on a envie de toucher là où l'écran
    // se noircit.
    float split = (place->name + place->time) / 2 + 1, half_step = place->step / 2;
    targets_add_sector(targets, CENTER,
                       sector(place, RING_EDGE + TOUCH_MARGIN, split, angle - half_step, angle + half_step),
                       (action_t){.type = ACTION_SLOT, .slot = slot});
    if (!active) {
        return;
    }
    float half = row->line_half / row->line, dash = DASH_HALF / place->time;
    paint_sector(page, CENTER, sector(place, row->line - SLOT_LINE / 2.0f, row->line + SLOT_LINE / 2.0f, angle - half,
                                      angle + half), PAINT_BLACK);
    // Le tiret est au centre, une heure de chaque côté. Chacune réagit sur la moitié de la place.
    targets_add_sector(targets, CENTER, sector(place, split, split + TIME_DEPTH, angle - half_step, angle),
                       (action_t){.type = ACTION_HOUR, .slot = slot});
    targets_add_sector(targets, CENTER, sector(place, split, split + TIME_DEPTH, angle, angle + half_step),
                       (action_t){.type = ACTION_HOUR, .slot = slot, .end = true});
    draw_time(page, place, shown->span.start, false, view->slots_react);
    draw_time(page, place, shown->span.end, true, view->slots_react);
    paint_sector(page, CENTER, sector(place, place->time - 1, place->time + 1, angle - dash, angle + dash), PAINT_BLACK);
}

void draw_slots_around(const view_t *view, page_t *page, targets_t *targets)
{
    int count = view->program.count, above = (count + 1) / 2;
    const row_t *row = count > 4 ? &FIVE : &FEW;
    for (int i = 0; i < count; i++) {
        bool below = i >= above;
        int in_row = below ? count - above : above, rank = below ? i - above : i;
        float degrees = (rank - (in_row - 1) / 2.0f) * row->step;
        gaps_t gaps = below ? BELOW : ABOVE;
        place_t place = {.below = below, .angle = degrees * DEGREE, .step = row->step * DEGREE, .row = row,
                         .name = row->line + gaps.name, .time = row->line + gaps.time};
        draw_slot(view, page, targets, view->order[i], &place);
    }
}

bool screen_name_fits(const char *name)
{
    return font_has(&font_arc_chosen, name) && font_has(&font_arc_name, name) &&
           paint_text_width(&font_arc_chosen, name) * FIVE.name_size / ARC_NAME_SIZE <= NAME_WIDTH_MAX;
}
