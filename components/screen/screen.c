// SPDX-License-Identifier: MPL-2.0
#include "screen.h"

#include "layout.h"
#include "zones.h"

int weekday(const view_t *view, int day)
{
    return (view->program.today + day + 3) % 7; // Le 1er janvier 1970 était un jeudi.
}

static void draw_title(const view_t *view, page_t *page)
{
    static const char *const NAMES[] = {"Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi", "Dimanche"};
    int day = view->shown_day;
    const char *name = day == 0 ? "Aujourd’hui" : day == 1 ? "Demain" : NAMES[weekday(view, day)];
    paint_text(page, &font_title, name, MARGIN, TITLE_Y, ALIGN_LEFT, PAINT_BLACK);
}

static void draw_battery(const view_t *view, page_t *page)
{
    const int width = 30, height = 16, tip = 3, edge = 2, gap = 2, x = SCREEN_WIDTH - MARGIN - width - tip;
    const int inset = edge + gap;
    paint_box(page, (rect_t){x, TITLE_Y, width, height}, 3, edge);
    paint_rect(page, (rect_t){x + width, TITLE_Y + 5, tip, height - 10}, PAINT_BLACK);
    paint_rect(page, (rect_t){x + inset, TITLE_Y + inset, (width - 2 * inset) * view->charge / 100, height - 2 * inset},
               PAINT_BLACK);
}

void screen_draw(const view_t *view, page_t *page, targets_t *targets)
{
    paint_clear(page);
    targets->count = 0;
    draw_title(view, page);
    draw_battery(view, page);
    draw_ring(view, page);
    draw_center(view, page);
    draw_slots_around(view, page, targets);
    draw_week(view, page, targets);
    draw_band(view, page, targets);
}
