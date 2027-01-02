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
#include "panel_rows.h"
#include "paper_parts.h"

#define WATCH_MS 10         // Entre deux lectures de l'état du dessin.
#define DRAWING_MAX_MS 5000 // Au-delà, l'écran est en panne.
#define STRIP_HEIGHT 128    // Multiple de 4.

static const char TAG[] = "paper_screen";

static const paper_events_t *events;
static TaskHandle_t watcher;
// Protège l'écran et ce qui suit : deux tâches s'en servent.
static SemaphoreHandle_t lock;
static page_t shown = {.width = PAPER_WIDTH, .height = PAPER_HEIGHT}; // Ce que montre l'écran.
static bool is_ready; // Faux après une panne : il faut le rallumer.
static bool is_shown; // Faux au départ et après une panne.
static rect_t stained; // Ce que les modes rapides ont sali. Vide si w est nul.

// Le panneau lit la page en colonnes, et la page est en mémoire externe. Une bande de quelques lignes tient dans le cache du processeur,
// la page entière non : chaque colonne la relirait depuis la mémoire externe.
static bool load(const page_t *page, rect_t zone)
{
    int bottom = zone.y + zone.h;
    for (int y = zone.y; y < bottom; y += STRIP_HEIGHT) {
        rect_t strip = {zone.x, y, zone.w, bottom - y < STRIP_HEIGHT ? bottom - y : STRIP_HEIGHT};
        if (!it8951_load(panel_area(strip), panel_rows, page)) {
            return false;
        }
    }
    return true;
}

static bool draw(const page_t *page, const rect_t *zones, int count, panel_mode_t mode)
{
    for (int i = 0; i < count; i++) {
        if (!load(page, zones[i]) || !it8951_start(panel_area(zones[i]), mode)) {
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
    // Ne sert qu'à trouver ce qui a changé. Comme la page, en mémoire externe s'il y en a une. Voir specs/design.md, « Les deux images de
    // l'écran ».
    shown.bits = heap_caps_malloc_prefer(PAGE_BYTES(PAPER_WIDTH, PAPER_HEIGHT), 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT,
                                         MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    is_ready = lock && shown.bits && it8951_init();
    return is_ready && xTaskCreate(watch, "screen", 4096, NULL, 6, &watcher) == pdPASS;
}
