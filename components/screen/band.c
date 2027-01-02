// SPDX-License-Identifier: MPL-2.0
// Le bandeau de message, en bas de l'écran. Pour l'instant, l'annonce d'un effet immédiat (SAI-11) : les problèmes sont
// dans le ticket #38.
#include <math.h>

#include "layout.h"
#include "zones.h"

#define BAND_TOP (SCREEN_HEIGHT - BAND_HEIGHT)
#define BAND_MIDDLE (BAND_TOP + BAND_LINE + (BAND_HEIGHT - BAND_LINE) / 2)

static void draw_effect(page_t *page, const char *text)
{
    int y = BAND_MIDDLE - font_medium.cap_height / 2, icon = BAND_MARGIN + BAND_ICON_RADIUS;
    paint_sector(page, (point_t){icon, BAND_MIDDLE}, (sector_t){0, BAND_ICON_RADIUS, 0, 2 * (float)M_PI}, PAINT_BLACK);
    paint_text(page, &font_medium, "!", icon, y, ALIGN_CENTER, PAINT_WHITE);
    paint_text(page, &font_medium, text, icon + BAND_ICON_RADIUS + BAND_ICON_GAP, y, ALIGN_LEFT, PAINT_BLACK);
}

void draw_band(const view_t *view, page_t *page, targets_t *targets)
{
    if (view->band != BAND_TURNS_ON && view->band != BAND_TURNS_OFF) {
        return;
    }
    const rect_t band = {0, BAND_TOP, SCREEN_WIDTH, BAND_HEIGHT};
    paint_rect(page, band, PAINT_WHITE);
    paint_rect(page, (rect_t){0, BAND_TOP, SCREEN_WIDTH, BAND_LINE}, PAINT_BLACK);
    targets_add_rect(targets, band, (action_t){.type = ACTION_ELSEWHERE}); // Il cache les jours dessous.
    draw_effect(page, view->band == BAND_TURNS_ON ? "La prise va s’allumer" : "La prise va s’éteindre");
    if (view->band_button == BUTTON_UNDO) {
        draw_button(page, targets, &(button_look_t){
            .text = "Annuler",
            .width = BUTTON_NARROW,
            .middle = BAND_MIDDLE,
            .top = BAND_TOP,
            .height = BAND_HEIGHT,
            .action = {.type = ACTION_BUTTON, .button = BUTTON_UNDO, .change = view->undo.number},
        });
    }
}
