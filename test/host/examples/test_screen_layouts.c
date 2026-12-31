// SPDX-License-Identifier: MPL-2.0
//
// Exemple : un firmware entier, joué sans matériel. trials/screen_layouts n'est pas modifié : on remplace
// seulement ses pilotes d'écran, de toucher, de molette et d'horloge. En attendant l'écran du produit, il montre
// comment se servir ensemble du parcours, de l'écran simulé et des images de référence.
#include <setjmp.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "epd.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "paint.h"
#include "reference.h"
#include "scenario.h"
#include "sim_clock.h"
#include "sim_screen.h"
#include "touch.h"
#include "unity.h"

#define PAGE_WIDTH 540
#define PAGE_HEIGHT 960
#define TICK_MS 10
#define TOUCH_QUEUE 256

void app_main(void);

static sim_clock_t sim_time;
static sim_screen_t screen;
static scenario_t scenario;
static int slowness = 1;  // Multiplie la durée de chaque dessin.
static jmp_buf finished;

// Pilotes simulés ----------------------------------------------------------------------------------

static struct {
    touch_sample_t samples[TOUCH_QUEUE];
    int first, count;
} touches;
static int held_pin = -1;

int64_t esp_timer_get_time(void)
{
    return sim_clock_us(&sim_time);
}

void vTaskDelay(int ticks)
{
    sim_clock_advance(&sim_time, ticks * TICK_MS);
}

// Les pilotes ont leur propre tâche : les gestes s'ajoutent à la file, même si le firmware est occupé.
static void collect_gestures(void)
{
    static const int PINS[] = {
        [SCENARIO_WHEEL_UP] = GPIO_NUM_37, [SCENARIO_WHEEL_PRESS] = GPIO_NUM_38, [SCENARIO_WHEEL_DOWN] = GPIO_NUM_39};
    scenario_event_t event;
    while (scenario_next(&scenario, &event)) {
        if (event.kind == SCENARIO_WHEEL) {
            held_pin = PINS[event.wheel];
        } else if (event.kind == SCENARIO_WHEEL_LIFT) {
            held_pin = -1;
        } else {
            TEST_ASSERT_TRUE_MESSAGE(touches.count < TOUCH_QUEUE, "Trop de positions en attente");
            // Le parcours suit la page, tenue en portrait. L'écran est en paysage.
            touches.samples[(touches.first + touches.count++) % TOUCH_QUEUE] = (touch_sample_t){
                .down = event.kind == SCENARIO_TOUCH, .x = event.y, .y = EPD_HEIGHT - 1 - event.x, .at_us = event.at_us};
        }
    }
}

bool touch_next(touch_sample_t *sample, int timeout_ms)
{
    collect_gestures();
    if (!touches.count && timeout_ms > 0) {
        sim_clock_advance(&sim_time, timeout_ms);
        collect_gestures();
    }
    if (touches.count) {
        *sample = touches.samples[touches.first];
        touches.first = (touches.first + 1) % TOUCH_QUEUE;
        touches.count--;
        return true;
    }
    if (scenario_is_over(&scenario) && sim_clock_us(&sim_time) >= scenario.end_us) {
        longjmp(finished, 1);  // La boucle du firmware ne finit jamais d'elle-même.
    }
    return false;
}

bool touch_init(void)
{
    return true;
}

bool touch_load_calibration(void)
{
    return true;
}

void touch_flush(void)
{
    touches.count = 0;
}

esp_err_t gpio_config(const gpio_config_t *config)
{
    (void)config;
    return ESP_OK;
}

int gpio_get_level(gpio_num_t pin)
{
    collect_gestures();
    return (int)pin != held_pin;
}

bool epd_init(void)
{
    return true;
}

typedef struct {
    epd_shader_t shader;
    const void *context;
} shading_t;

static uint8_t shade(int x, int y, const void *context)
{
    const shading_t *shading = context;
    return shading->shader(x, y, shading->context) * 255 / EPD_WHITE;
}

bool epd_load(epd_rect_t rect, epd_shader_t shader, const void *context)
{
    shading_t shading = {shader, context};
    sim_screen_load(&screen, (sim_area_t){rect.x, rect.y, rect.w, rect.h}, shade, &shading);
    return true;
}

bool epd_start(epd_rect_t rect, epd_mode_t mode)
{
    screen.draw_ms = (mode == EPD_MODE_6 ? SIM_SCREEN_A2_MS : SIM_SCREEN_GC16_MS) * slowness;
    sim_screen_start(&screen, (sim_area_t){rect.x, rect.y, rect.w, rect.h});
    return true;
}

bool epd_active(uint16_t *engines)
{
    *engines = !sim_screen_is_idle(&screen);
    return true;
}

bool epd_wait_idle(void)
{
    sim_screen_wait_idle(&screen);
    return true;
}

// Copies de epd.c, qui dépend du matériel.
bool epd_overlap(epd_rect_t a, epd_rect_t b)
{
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

static int min(int a, int b)
{
    return a < b ? a : b;
}

static int max(int a, int b)
{
    return a > b ? a : b;
}

epd_rect_t epd_union(epd_rect_t a, epd_rect_t b)
{
    int x = min(a.x, b.x), y = min(a.y, b.y);
    return (epd_rect_t){x, y, max(a.x + a.w, b.x + b.w) - x, max(a.y + a.h, b.y + b.h) - y};
}

// Images -------------------------------------------------------------------------------------------------

// L'écran tel que l'utilisateur le tient, en portrait.
static image_t photograph(void)
{
    image_t page = image_create(PAGE_WIDTH, PAGE_HEIGHT);
    sim_screen_update(&screen);
    for (int y = 0; y < EPD_HEIGHT; y++) {
        for (int x = 0; x < EPD_WIDTH; x++) {
            int page_x = x, page_y = y;
            paint_from_screen(&page_x, &page_y);
            image_set(&page, page_x, page_y, image_get(&screen.shown, x, y));
        }
    }
    return page;
}

static void check_screen(void *name)
{
    image_t page = photograph();
    reference_check(&page, name, REFERENCE_PLAIN);
    image_free(&page);
}

static void keep_screen(void *image)
{
    *(image_t *)image = photograph();
}

// Joue le parcours du début à la fin.
static void run_firmware(void)
{
    if (setjmp(finished) == 0) {
        app_main();
        TEST_FAIL_MESSAGE("Le firmware s'est arrêté");
    }
}

// Le firmware garde son état dans des variables globales : l'horloge continue d'un test à l'autre, et chaque
// parcours se termine écran réveillé.
void setUp(void)
{
    slowness = 1;
    screen.overlap_count = 0;
    held_pin = -1;
    touches.count = 0;
    scenario_init(&scenario, &sim_time);
    scenario_wait(&scenario, 3000);  // Démarrage.
}

void tearDown(void) {}

// Tests ----------------------------------------------------------------------------------------------------

// Les places touchées, lues sur trial_start.png : on vérifie ainsi que chaque zone est là où on la voit.
#define OBJECTIF 177, 712
#define LONG_SLOT 366, 716
#define TIGRE 175, 164
#define TIGRE_START 130, 142

static void test_walk_through_the_screens(void)
{
    scenario_call(&scenario, check_screen, "trial_start");
    scenario_tap(&scenario, OBJECTIF);
    scenario_wait(&scenario, 1000);
    scenario_call(&scenario, check_screen, "trial_slot_added");
    scenario_wait(&scenario, 30000);  // Temporisation, envoi, puis confirmation.
    scenario_wheel(&scenario, SCENARIO_WHEEL_UP);
    scenario_wait(&scenario, 1000);
    scenario_call(&scenario, check_screen, "trial_sheet");
    run_firmware();
}

// Un tracé : le doigt ouvre le cadran sur l'heure de début de Tigre, puis tourne sur un anneau.
static void test_stroke_on_the_dial(void)
{
    static sim_stroke_t stroke;
    scenario_tap(&scenario, TIGRE_START);
    scenario_wait(&scenario, 1000);
    sim_stroke_begin(&stroke, 270, 210);
    sim_stroke_hold(&stroke, 100);
    sim_stroke_turn(&stroke, 236, 304, 90, 800);
    scenario_stroke(&scenario, &stroke);
    scenario_wait(&scenario, 1000);
    scenario_call(&scenario, check_screen, "trial_dial");
    run_firmware();
}

static image_t play_quick_taps(int times_slower)
{
    image_t end = {0};
    setUp();
    slowness = times_slower;
    scenario_wait(&scenario, 20000);
    scenario_tap(&scenario, OBJECTIF);
    scenario_tap(&scenario, LONG_SLOT);
    scenario_tap(&scenario, TIGRE);
    scenario_wait(&scenario, 60000);
    scenario_call(&scenario, keep_screen, &end);
    run_firmware();
    return end;
}

// Trois appuis en une demi-seconde. Avec un écran vingt fois plus lent, le résultat est le même.
static void test_slow_screen_loses_no_tap(void)
{
    image_t normal = play_quick_taps(1), slow = play_quick_taps(20);
    TEST_ASSERT_TRUE(image_equal(&normal, &slow));
    TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
    image_free(&normal);
    image_free(&slow);
}

// Des gestes au hasard : ni débordement, ni calcul indéfini, ni dessin sur une zone encore en cours de dessin.
static void random_gestures(random_t *random)
{
    setUp();
    for (int i = 0; i < 20; i++) {
        scenario_random_gesture(&scenario, random, PAGE_WIDTH, PAGE_HEIGHT);
    }
    run_firmware();
    TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
}

static void test_random_gestures(void)
{
    random_runs(10, random_gestures);
}

int main(void)
{
    sim_clock_init(&sim_time, 0);
    sim_screen_init(&screen, &sim_time, EPD_WIDTH, EPD_HEIGHT);
    UNITY_BEGIN();
    RUN_TEST(test_walk_through_the_screens);
    RUN_TEST(test_stroke_on_the_dial);
    RUN_TEST(test_slow_screen_loses_no_tap);
    RUN_TEST(test_random_gestures);  // En dernier : ces gestes changent aussi les réglages du firmware.
    int failures = UNITY_END();
    sim_screen_free(&screen);
    return failures;
}
