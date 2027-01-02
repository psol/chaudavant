// SPDX-License-Identifier: MPL-2.0
// Le semainier : un petit anneau par jour, avec la logique du grand. Il réunit les plages choisies.
#include <math.h>

#include "lanes.h"
#include "layout.h"
#include "zones.h"

// Rayons des plages du matin et de l'après-midi.
static const float MORNING[] = {9, 18}, AFTERNOON[] = {20, 26};
#define WEEK_THICKNESS 3
#define UNDERLINE_GAP 10
#define UNDERLINE 5

static void draw_part(page_t *page, point_t center, const float radii[2], int start, int end)
{
    const float radians = 2 * (float)M_PI / HALF_DAY;
    paint_sector(page, center, (sector_t){radii[0], radii[1], start * radians, end * radians}, PAINT_BLACK);
}

void draw_week(const view_t *view, page_t *page, targets_t *targets, int center_y, int bottom)
{
    static const char *const NAMES[] = {"lun.", "mar.", "mer.", "jeu.", "ven.", "sam.", "dim."};
    for (int day = 0; day < DAY_COUNT; day++) {
        point_t center = {WEEK_X + day * WEEK_STEP, center_y};
        day_union_t on = day_union(&view->program, day);
        for (int i = 0; i < on.count; i++) {
            span_t span = on.spans[i];
            draw_part(page, center, MORNING, span.start, span.end < HALF_DAY ? span.end : HALF_DAY);
            draw_part(page, center, AFTERNOON, span.start > HALF_DAY ? span.start - HALF_DAY : 0, span.end - HALF_DAY);
        }
        paint_ring(page, center, WEEK_RADIUS, WEEK_THICKNESS);
        const char *name = NAMES[weekday(view, day)];
        int name_y = center_y + WEEK_NAME_GAP, width = paint_text_width(&font_small, name);
        paint_text(page, &font_small, name, center.x, name_y, ALIGN_CENTER, PAINT_BLACK);
        if (day == view->shown_day) {
            paint_rounded(page, (rect_t){center.x - width / 2, name_y + font_small.cap_height + UNDERLINE_GAP, width,
                                         UNDERLINE}, UNDERLINE / 2, PAINT_BLACK);
        }
        targets_add_rect(targets, (rect_t){center.x - WEEK_STEP / 2, center_y - WEEK_TOP, WEEK_STEP,
                                           bottom - center_y + WEEK_TOP},
                         (action_t){.type = ACTION_DAY, .day = day});
    }
}
