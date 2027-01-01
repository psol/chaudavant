// SPDX-License-Identifier: MPL-2.0
// Le centre de l'anneau : l'heure ou le logo.
#include <stdio.h>

#include "layout.h"
#include "logo.h"
#include "zones.h"

// Dans le style du nom du logo : chaque caractère est plus gras que le précédent. Le zéro devant, comme dans 07:30,
// garde les cinq graisses.
static void draw_hour(page_t *page, int minute)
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
        paint_text(page, font, text, x, RING_Y - font->cap_height / 2, ALIGN_LEFT, PAINT_BLACK);
        x += paint_text_width(font, text);
    }
}

void draw_center(const view_t *view, page_t *page)
{
    switch (view->center) {
    case CENTER_LOGO:
        paint_image(page, logo_bits, LOGO_WIDTH, LOGO_HEIGHT, RING_X - LOGO_MIDDLE_X, RING_Y - LOGO_MIDDLE_Y);
        break;
    case CENTER_NOTHING:
        break;
    // Pas encore dessinés : la prise dans le ticket #36, le chat « Problème » et « non vérifiée » dans #38.
    case CENTER_PLUG_WAITING:
    case CENTER_PLUG_CHECKED:
    case CENTER_PROBLEM:
    case CENTER_HOUR_UNVERIFIED:
    case CENTER_HOUR:
        draw_hour(page, view->minute);
        break;
    }
}
