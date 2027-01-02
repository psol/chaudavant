// SPDX-License-Identifier: MPL-2.0
// Le bouton du bandeau et de la feuille.
#include "layout.h"
#include "zones.h"

void draw_button(page_t *page, targets_t *targets, const button_look_t *look)
{
    rect_t frame = {SCREEN_WIDTH - BAND_MARGIN - look->width, look->middle - BUTTON_HEIGHT / 2, look->width, BUTTON_HEIGHT};
    paint_box(page, frame, BUTTON_CORNER, BUTTON_STROKE);
    paint_text(page, &font_button, look->text, frame.x + look->width / 2, look->middle - font_button.cap_height / 2,
               ALIGN_CENTER, PAINT_BLACK);
    if (look->gray) {
        paint_fade(page, frame);
        return;
    }
    int left = frame.x - BUTTON_TOUCH;
    targets_add_rect(targets, (rect_t){left, look->top, SCREEN_WIDTH - left, look->height}, look->action);
}
