// SPDX-License-Identifier: MPL-2.0
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "paper_parts.h"

#define POLL_MS 10

static const gpio_num_t PINS[] = {
    [WHEEL_UP] = GPIO_NUM_37,
    [WHEEL_PRESS] = GPIO_NUM_38,
    [WHEEL_DOWN] = GPIO_NUM_39,
};
#define NO_WHEEL (-1)

static const paper_events_t *events;

static int read_pins(void)
{
    for (int i = 0; i < 3; i++) {
        if (!gpio_get_level(PINS[i])) {
            return i;
        }
    }
    return NO_WHEEL;
}

// Deux lectures identiques valident un geste. Tenue, la molette n'en fait qu'un.
static void poll(void *context)
{
    (void)context;
    int candidate = NO_WHEEL, held = NO_WHEEL;
    while (true) {
        int pressed = read_pins();
        if (pressed == candidate && pressed != held) {
            held = pressed;
            if (held != NO_WHEEL) {
                events->wheel(held);
            }
        }
        candidate = pressed;
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

bool paper_wheel_start(const paper_events_t *paper_events)
{
    events = paper_events;
    gpio_config_t config = {
        .pin_bit_mask = BIT64(PINS[WHEEL_UP]) | BIT64(PINS[WHEEL_PRESS]) | BIT64(PINS[WHEEL_DOWN]),
        .mode = GPIO_MODE_INPUT,
    };
    return gpio_config(&config) == ESP_OK && xTaskCreate(poll, "wheel", 3072, NULL, 5, NULL) == pdPASS;
}
