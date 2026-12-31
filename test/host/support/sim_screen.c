// SPDX-License-Identifier: MPL-2.0
#include "sim_screen.h"

#include <string.h>

#include "unity.h"

void sim_screen_init(sim_screen_t *screen, sim_clock_t *clock, int width, int height)
{
    *screen = (sim_screen_t){
        .clock = clock,
        .draw_ms = SIM_SCREEN_A2_MS,
        .loaded = image_create(width, height),
        .shown = image_create(width, height),
    };
}

void sim_screen_free(sim_screen_t *screen)
{
    image_free(&screen->loaded);
    image_free(&screen->shown);
}

static void check_area(const sim_screen_t *screen, sim_area_t area)
{
    TEST_ASSERT_TRUE_MESSAGE(area.x >= 0 && area.y >= 0 && area.width > 0 && area.height > 0 &&
                                 area.x + area.width <= screen->loaded.width &&
                                 area.y + area.height <= screen->loaded.height,
                             "Zone vide ou hors de l'écran");
}

static bool overlap(sim_area_t a, sim_area_t b)
{
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}

void sim_screen_load(sim_screen_t *screen, sim_area_t area, sim_shader_t shader, const void *context)
{
    check_area(screen, area);
    sim_screen_update(screen);
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            image_set(&screen->loaded, x, y, shader(x, y, context));
        }
    }
}

void sim_screen_update(sim_screen_t *screen)
{
    for (int i = 0; i < SIM_SCREEN_DRAWINGS; i++) {
        if (!screen->drawings[i].busy || screen->drawings[i].end_us > screen->clock->us) {
            continue;
        }
        sim_area_t area = screen->drawings[i].area;
        screen->drawings[i].busy = false;
        for (int y = area.y; y < area.y + area.height; y++) {
            size_t offset = (size_t)y * screen->shown.width + area.x;
            memcpy(screen->shown.pixels + offset, screen->loaded.pixels + offset, area.width);
        }
    }
}

void sim_screen_start(sim_screen_t *screen, sim_area_t area)
{
    check_area(screen, area);
    sim_screen_update(screen);
    int place = -1;
    for (int i = 0; i < SIM_SCREEN_DRAWINGS; i++) {
        if (!screen->drawings[i].busy) {
            place = i;
        } else if (overlap(screen->drawings[i].area, area)) {
            screen->overlap_count++;
        }
    }
    TEST_ASSERT_TRUE_MESSAGE(place >= 0, "Trop de dessins à la fois");
    screen->drawings[place].busy = true;
    screen->drawings[place].area = area;
    screen->drawings[place].end_us = screen->clock->us + screen->draw_ms * INT64_C(1000);
    screen->draw_count++;
    sim_screen_update(screen);  // Un dessin de 0 ms est déjà fini.
}

static int64_t last_end_us(const sim_screen_t *screen)
{
    int64_t last = 0;
    for (int i = 0; i < SIM_SCREEN_DRAWINGS; i++) {
        if (screen->drawings[i].busy && screen->drawings[i].end_us > last) {
            last = screen->drawings[i].end_us;
        }
    }
    return last;
}

bool sim_screen_is_idle(sim_screen_t *screen)
{
    sim_screen_update(screen);
    return last_end_us(screen) == 0;
}

void sim_screen_wait_idle(sim_screen_t *screen)
{
    if (!sim_screen_is_idle(screen)) {
        sim_clock_advance_us(screen->clock, last_end_us(screen) - screen->clock->us);
        sim_screen_update(screen);
    }
}
