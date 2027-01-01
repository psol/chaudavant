// SPDX-License-Identifier: MPL-2.0
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "display.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "journal.h"
#include "page_changes.h"
#include "paper.h"
#include "screen.h"

#define ROUNDS 10
#define BYTES PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)

static int64_t touched_us; // Dernier appui, 0 s'il a déjà sa réponse.
static int64_t shown_us;

static int since_ms(int64_t start)
{
    return (esp_timer_get_time() - start) / 1000;
}

// Les mesures --------------------------------------------------------------------------------------------

static int drawing_us(const view_t *view, page_t *page)
{
    static targets_t targets;
    int64_t start = esp_timer_get_time();
    for (int i = 0; i < ROUNDS; i++) {
        screen_draw(view, page, &targets);
    }
    return (esp_timer_get_time() - start) / ROUNDS;
}

static int comparing_us(const page_t *before, const page_t *after)
{
    rect_t zones[PAGE_CHANGES_MAX];
    int64_t start = esp_timer_get_time();
    for (int i = 0; i < ROUNDS; i++) {
        page_changes(before, after, zones);
    }
    return (esp_timer_get_time() - start) / ROUNDS;
}

// La lecture point par point du transfert vers l'écran, sans le bus.
static int reading_us(const page_t *page)
{
    static volatile int black;
    int64_t start = esp_timer_get_time();
    for (int x = 0; x < page->width; x++) {
        for (int y = 0; y < page->height; y++) {
            black += paint_is_black(page, x, y);
        }
    }
    return esp_timer_get_time() - start;
}

void display_measure(const view_t *view)
{
    page_t internal = {SCREEN_WIDTH, SCREEN_HEIGHT, heap_caps_malloc(BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)};
    page_t external = {SCREEN_WIDTH, SCREEN_HEIGHT, heap_caps_malloc(BYTES, MALLOC_CAP_SPIRAM)};
    page_t other = {SCREEN_WIDTH, SCREEN_HEIGHT, heap_caps_malloc(BYTES, MALLOC_CAP_SPIRAM)};
    if (internal.bits && external.bits && other.bits) {
        printf("SPEED draw: internal %d us, external %d us\n", drawing_us(view, &internal), drawing_us(view, &external));
        memcpy(other.bits, internal.bits, BYTES);
        printf("SPEED compare with the external copy: internal %d us, external %d us\n", comparing_us(&other, &internal),
               comparing_us(&other, &external));
        printf("SPEED read: internal %d us, external %d us\n", reading_us(&internal), reading_us(&external));
    } else {
        printf("SPEED not measured: no memory\n");
    }
    heap_caps_free(internal.bits);
    heap_caps_free(external.bits);
    heap_caps_free(other.bits);
}

// L'écran ------------------------------------------------------------------------------------------------

static void touched(int x, int y, uint32_t ms)
{
    touched_us = esp_timer_get_time();
    post_action((action_t){.type = ACTION_TOUCH, .point = {x, y, ms}});
}

static void lifted(void)
{
    post_action((action_t){.type = ACTION_LIFT});
}

static void wheel(wheel_t direction)
{
    if (direction != WHEEL_PRESS) {
        touched_us = esp_timer_get_time();
        post_action((action_t){.type = direction == WHEEL_UP ? ACTION_WHEEL_UP : ACTION_WHEEL_DOWN});
    }
}

static void drawn(void)
{
    printf("DRAWN in %d ms\n", since_ms(shown_us));
    post_action((action_t){.type = ACTION_SCREEN_DRAWN});
}

bool display_start(void)
{
    static const paper_events_t EVENTS = {touched, post_finger_move, lifted, wheel, drawn};
    if (!paper_init(&EVENTS)) {
        return false;
    }
    journal_init(PAPER_SPI_HOST, PAPER_CARD_SELECT);
    return true;
}

void display_show(const page_t *page, show_t what)
{
    shown_us = esp_timer_get_time();
    int waited = touched_us ? since_ms(touched_us) : 0; // Depuis le geste jusqu'à l'image prête, dessinée en mémoire.
    touched_us = 0;
    paper_show(page, what == SHOW_DIAL ? PAPER_FAST : PAPER_CHANGES);
    printf("SHOW %s sent in %d ms, gesture %d ms before\n", what == SHOW_DIAL ? "dial" : "screen", since_ms(shown_us), waited);
}

void display_write_journal(const journal_event_t *event)
{
    journal_add(event);
}
