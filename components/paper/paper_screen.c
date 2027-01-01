// SPDX-License-Identifier: MPL-2.0
#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "it8951.h"
#include "page_changes.h"
#include "paper_parts.h"

#define WATCH_MS 10         // Entre deux lectures de l'état du dessin.
#define DRAWING_MAX_MS 5000 // Au-delà, l'écran est en panne.

static const char TAG[] = "paper_screen";

static const paper_events_t *events;
static TaskHandle_t watcher;
// Protège l'écran et ce qui suit : deux tâches s'en servent.
static SemaphoreHandle_t lock;
static page_t shown = {.width = PAPER_WIDTH, .height = PAPER_HEIGHT}; // Ce que montre l'écran.
static bool is_ready; // Faux après une panne : il faut le rallumer.
static bool is_shown; // Faux au départ et après une panne.
static rect_t stained; // Ce que les modes rapides ont sali. Vide si w est nul.

// Le panneau est en paysage : la page y est tournée d'un quart de tour.
static bool panel_is_black(int x, int y, const void *context)
{
    return paint_is_black(context, PAPER_WIDTH - 1 - y, x);
}

static panel_area_t to_panel(rect_t rect)
{
    int left = rect.y & ~3, right = (rect.y + rect.h + 3) & ~3;
    return (panel_area_t){left, PAPER_WIDTH - rect.x - rect.w, right - left, rect.w};
}

static bool draw(const page_t *page, const rect_t *zones, int count, panel_mode_t mode)
{
    for (int i = 0; i < count; i++) {
        panel_area_t area = to_panel(zones[i]);
        if (!it8951_load(area, panel_is_black, page) || !it8951_start(area, mode)) {
            return false;
        }
    }
    return true;
}

void paper_show(const page_t *page, paper_mode_t mode)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    rect_t zones[PAGE_CHANGES_MAX] = {{0, 0, PAPER_WIDTH, PAPER_HEIGHT}};
    is_ready = is_ready || it8951_init();
    bool whole = mode == PAPER_WHOLE || !is_shown, fast = !whole && mode == PAPER_FAST;
    int count = whole ? 1 : page_changes(&shown, page, zones);
    if (fast) {
        for (int i = 0; i < count; i++) {
            stained = stained.w ? rect_join(stained, zones[i]) : zones[i];
        }
    } else {
        if (stained.w && !whole) {
            count = page_changes_add(zones, count, stained);
        }
        stained = (rect_t){0};
    }
    is_ready = is_shown = is_ready && draw(page, zones, count, fast ? PANEL_A2 : PANEL_GC16);
    memcpy(shown.bits, page->bits, PAGE_BYTES(PAPER_WIDTH, PAPER_HEIGHT));
    if (!is_shown) {
        ESP_LOGE(TAG, "No answer from the screen");
    }
    xSemaphoreGive(lock);
    xTaskNotifyGive(watcher);
}

// Vrai si le dessin est fini ou ne finira pas.
static bool is_over(int64_t started_ms)
{
    bool drawing = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (is_shown && (!it8951_is_drawing(&drawing) || esp_timer_get_time() / 1000 - started_ms > DRAWING_MAX_MS)) {
        ESP_LOGE(TAG, "The drawing does not end");
        is_ready = is_shown = drawing = false;
    }
    xSemaphoreGive(lock);
    return !drawing;
}

static void watch(void *context)
{
    (void)context;
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        int64_t started_ms = esp_timer_get_time() / 1000;
        while (!is_over(started_ms)) {
            vTaskDelay(pdMS_TO_TICKS(WATCH_MS));
        }
        events->drawn();
    }
}

bool paper_screen_start(const paper_events_t *paper_events)
{
    events = paper_events;
    lock = xSemaphoreCreateMutex();
    // En mémoire externe s'il y en a une : la mémoire interne n'a la place que pour la page qu'on dessine. Cette copie ne sert qu'à
    // trouver ce qui a changé, elle n'est jamais envoyée à l'écran. Voir specs/design.md, « Les deux images de l'écran ».
    shown.bits = heap_caps_malloc_prefer(PAGE_BYTES(PAPER_WIDTH, PAPER_HEIGHT), 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT,
                                         MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    is_ready = lock && shown.bits && it8951_init();
    return is_ready && xTaskCreate(watch, "screen", 4096, NULL, 6, &watcher) == pdPASS;
}
