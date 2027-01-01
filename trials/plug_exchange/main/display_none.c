// SPDX-License-Identifier: MPL-2.0
#include "display.h"
#include "esp_timer.h"

#define DRAW_US 450000 // Un dessin de l'écran.

static esp_timer_handle_t drawing;

static void drawn(void *context)
{
    post_action((action_t){.type = ACTION_SCREEN_DRAWN});
}

void display_measure(const view_t *view)
{
}

bool display_start(void)
{
    const esp_timer_create_args_t timer = {.callback = drawn, .name = "drawn"};
    return esp_timer_create(&timer, &drawing) == ESP_OK;
}

void display_show(const page_t *page, show_t what)
{
    esp_timer_start_once(drawing, DRAW_US);
}

void display_write_journal(const journal_event_t *event)
{
}
