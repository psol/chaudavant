// SPDX-License-Identifier: MPL-2.0
#include "bench.h"

#include <stdio.h>

#include "epd.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "touch.h"

// Réglages.
#define REPEATS 6  // Alterne noir et blanc.
#define SECOND_START_MS 50
#define TINY_ZONES 20  // Plus que les 16 bits du registre des moteurs.
#define TRACE_TIMEOUT_US 5000000

typedef struct {
    const char *name;
    epd_rect_t rect;
} zone_t;

typedef struct {
    int64_t min, max, sum;
    int count;
} stat_t;

static const zone_t zones[] = {
    {"small 48x48", {456, 240, 48, 48}},
    {"hour 320x120", {320, 208, 320, 120}},
    {"full 960x540", {0, 0, EPD_WIDTH, EPD_HEIGHT}},
};
static const epd_mode_t modes[] = {EPD_MODE_DU, EPD_MODE_6, EPD_MODE_7, EPD_MODE_GL16,
                                   EPD_MODE_GC16};
static const char *const mode_names[] = {
    [EPD_MODE_INIT] = "INIT", [EPD_MODE_DU] = "DU",     [EPD_MODE_GC16] = "GC16",
    [EPD_MODE_GL16] = "GL16", [EPD_MODE_6] = "MODE6", [EPD_MODE_7] = "MODE7",
};
static const epd_rect_t screen = {0, 0, EPD_WIDTH, EPD_HEIGHT};

static void add(stat_t *stat, int64_t value)
{
    stat->min = stat->count == 0 || value < stat->min ? value : stat->min;
    stat->max = stat->count == 0 || value > stat->max ? value : stat->max;
    stat->sum += value;
    stat->count++;
}

static void print_stat(const char *label, const stat_t *stat)
{
    printf(" | %s %.1f/%.1f/%.1f", label, stat->min / 1000.0,
           stat->sum / 1000.0 / stat->count, stat->max / 1000.0);
}

static bool clear(epd_mode_t mode)
{
    return epd_fill(screen, EPD_WHITE) && epd_start(screen, mode) && epd_wait_idle();
}

static bool measure_transfer(void)
{
    static const int clocks[] = {10000000, 20000000, 40000000};
    for (int c = 0; c < 3; c++) {
        if (!epd_set_write_clock(clocks[c])) {
            return false;
        }
        for (int z = 0; z < 3; z++) {
            stat_t stat = {0};
            for (int i = 0; i < REPEATS; i++) {
                int64_t start = esp_timer_get_time();
                if (!epd_fill(zones[z].rect, EPD_WHITE)) {
                    return false;
                }
                add(&stat, esp_timer_get_time() - start);
            }
            printf("TRANSFER %d MHz | %s", clocks[c] / 1000000, zones[z].name);
            print_stat("ms", &stat);
            printf("\n");
        }
    }
    return true;
}

// command : envoi de la commande. first : attente jusqu'au premier moteur actif.
// refresh : du début de la commande à la fin annoncée par le contrôleur.
static bool measure_mode(epd_mode_t mode, const zone_t *zone)
{
    stat_t command = {0}, first = {0}, refresh = {0};
    if (!clear(EPD_MODE_GC16)) {
        return false;
    }
    for (int i = 0; i < REPEATS; i++) {
        uint16_t engines = 0;
        if (!epd_fill(zone->rect, i % 2 ? EPD_WHITE : EPD_BLACK)) {
            return false;
        }
        int64_t start = esp_timer_get_time();
        if (!epd_start(zone->rect, mode)) {
            return false;
        }
        add(&command, esp_timer_get_time() - start);
        while (!engines) {
            if (!epd_active(&engines) || esp_timer_get_time() - start > TRACE_TIMEOUT_US) {
                return false;
            }
        }
        add(&first, esp_timer_get_time() - start);
        if (!epd_wait_idle()) {
            return false;
        }
        add(&refresh, esp_timer_get_time() - start);
    }
    printf("REFRESH %-5s | %s", mode_names[mode], zone->name);
    print_stat("command", &command);
    print_stat("first", &first);
    print_stat("refresh", &refresh);
    printf("\n");
    return true;
}

// Écrit chaque changement des moteurs actifs, jusqu'à la fin de tous les dessins.
static bool trace_engines(int64_t start)
{
    uint16_t previous = 0, engines;
    bool seen = false;
    while (esp_timer_get_time() - start < TRACE_TIMEOUT_US) {
        if (!epd_active(&engines)) {
            return false;
        }
        if (engines != previous) {
            printf("  %7.1f ms engines %04x\n", (esp_timer_get_time() - start) / 1000.0, engines);
            seen = true;
            previous = engines;
        }
        if (seen && !engines) {
            return true;
        }
        vTaskDelay(1);
    }
    return false;
}

// Lance un second dessin pendant le premier, sans attendre.
static bool measure_pair(const char *title, epd_rect_t a, epd_mode_t mode_a, epd_rect_t b,
                         epd_mode_t mode_b)
{
    uint16_t engines;
    printf("PAIR %s: %s then %s after %d ms\n", title, mode_names[mode_a], mode_names[mode_b],
           SECOND_START_MS);
    if (!clear(EPD_MODE_GC16) || !epd_fill(a, EPD_BLACK)) {
        return false;
    }
    int64_t start = esp_timer_get_time();
    if (!epd_start(a, mode_a)) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(SECOND_START_MS));
    if (!epd_active(&engines)) {
        return false;
    }
    int64_t before = esp_timer_get_time();
    printf("  %7.1f ms engines %04x before the second\n", (before - start) / 1000.0, engines);
    if (!epd_fill(b, epd_overlap(a, b) ? EPD_WHITE : EPD_BLACK) || !epd_start(b, mode_b)) {
        return false;
    }
    int64_t after = esp_timer_get_time();
    printf("  %7.1f ms second accepted, %.1f ms to load and start it\n", (after - start) / 1000.0,
           (after - before) / 1000.0);
    return trace_engines(start);
}

static bool measure_many(epd_mode_t mode)
{
    printf("MANY %d zones 48x48, %s, started back to back\n", TINY_ZONES, mode_names[mode]);
    if (!clear(EPD_MODE_GC16)) {
        return false;
    }
    int64_t started_us[TINY_ZONES];
    uint16_t active[TINY_ZONES];
    int64_t start = esp_timer_get_time();
    for (int i = 0; i < TINY_ZONES; i++) {
        epd_rect_t rect = {40 + i % 10 * 88, 120 + i / 10 * 160, 48, 48};
        uint16_t engines;
        if (!epd_fill(rect, EPD_BLACK) || !epd_start(rect, mode) || !epd_active(&engines)) {
            return false;
        }
        started_us[i] = esp_timer_get_time() - start;
        active[i] = engines;
    }
    // On n'écrit qu'après la fin : le port série ralentirait les lancements.
    bool ok = epd_wait_idle();
    int64_t end = esp_timer_get_time() - start;
    for (int i = 0; i < TINY_ZONES; i++) {
        printf("  %7.1f ms zone %2d started, engines %04x\n", started_us[i] / 1000.0, i + 1,
               active[i]);
    }
    printf("  %7.1f ms all done\n", end / 1000.0);
    return ok;
}

bool bench_run(void)
{
    static const epd_rect_t left = {80, 200, 200, 120};
    static const epd_rect_t right = {640, 200, 200, 120};
    float celsius;

    printf("BENCH start, times in ms as min/mean/max\n");
    if (touch_read_temperature(&celsius)) {
        printf("TEMPERATURE %.1f C\n", celsius);
    }
    int64_t start = esp_timer_get_time();
    if (!clear(EPD_MODE_INIT)) {
        return false;
    }
    printf("REFRESH INIT  | full 960x540 | transfer and refresh %.1f\n",
           (esp_timer_get_time() - start) / 1000.0);

    bool ok = measure_transfer();
    for (int m = 0; ok && m < 5; m++) {
        for (int z = 0; ok && z < 3; z++) {
            ok = measure_mode(modes[m], &zones[z]);
        }
    }
    // Le même endroit en dernier : c'est le seul cas où un blocage est connu.
    ok = ok && measure_pair("two zones", left, EPD_MODE_DU, right, EPD_MODE_DU) &&
         measure_pair("two zones", left, EPD_MODE_GC16, right, EPD_MODE_6) &&
         measure_many(EPD_MODE_DU) &&
         measure_pair("same zone", left, EPD_MODE_DU, left, EPD_MODE_DU);
    printf("BENCH %s\n", ok ? "done" : "FAILED: the screen controller stopped answering");
    return ok;
}
