// SPDX-License-Identifier: MPL-2.0
#include "touch.h"

#include <stdio.h>

#include "driver/i2c_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"

#define PIN_SDA GPIO_NUM_21
#define PIN_SCL GPIO_NUM_22
#define I2C_TIMEOUT_MS 50
#define QUEUE_LENGTH 128
#define PANEL_HEIGHT 540
#define NVS_NAMESPACE "touch"
#define NVS_KEY "calibration"

#define REG_CONFIG 0x8047
#define REG_REFRESH_RATE 0x8056
#define REG_STATUS 0x814E
#define REG_POINT 0x8150
#define STATUS_READY 0x80

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t gt911;
static i2c_master_dev_handle_t sht30;
static QueueHandle_t samples;
static const touch_calibration_t identity = {1, 0, 1, 0};
static touch_calibration_t calibration = {1, 0, 1, 0};

static bool read_register(uint16_t address, uint8_t *data, int size)
{
    uint8_t bytes[] = {address >> 8, address & 0xff};
    return i2c_master_transmit_receive(gt911, bytes, sizeof(bytes), data, size,
                                       I2C_TIMEOUT_MS) == ESP_OK;
}

static bool clear_status(void)
{
    uint8_t bytes[] = {REG_STATUS >> 8, REG_STATUS & 0xff, 0};
    return i2c_master_transmit(gt911, bytes, sizeof(bytes), I2C_TIMEOUT_MS) == ESP_OK;
}

// On interroge toutes les millisecondes au lieu d'attendre l'interruption : la cadence mesurée
// est alors celle du GT911, quel que soit le réglage de sa broche INT.
static void poll(void *arg)
{
    bool was_down = false;
    TickType_t wake = xTaskGetTickCount();
    while (true) {
        uint8_t status;
        if (read_register(REG_STATUS, &status, 1) && (status & STATUS_READY)) {
            touch_sample_t sample = {.at_us = esp_timer_get_time()};
            uint8_t point[4];
            sample.down = (status & 0x0f) && read_register(REG_POINT, point, sizeof(point));
            if (sample.down) {
                sample.x = point[3] << 8 | point[2];
                sample.y = PANEL_HEIGHT - 1 - (point[1] << 8 | point[0]);
            }
            clear_status();
            if (sample.down || was_down) {
                xQueueSend(samples, &sample, 0);
            }
            was_down = sample.down;
        }
        // Si la lecture a dépassé 1 ms, on repart de maintenant, sans rattrapage.
        if (!xTaskDelayUntil(&wake, 1)) {
            vTaskDelay(1);
            wake = xTaskGetTickCount();
        }
    }
}

static bool add_device(uint8_t address, int hz, i2c_master_dev_handle_t *device)
{
    i2c_device_config_t config = {.device_address = address, .scl_speed_hz = hz};
    return i2c_master_bus_add_device(bus, &config, device) == ESP_OK;
}

bool touch_init(void)
{
    esp_err_t nvs = nvs_flash_init();
    if (nvs == ESP_ERR_NVS_NO_FREE_PAGES || nvs == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs = nvs_flash_init();
    }
    if (nvs != ESP_OK) {
        return false;
    }
    i2c_master_bus_config_t config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    if (i2c_new_master_bus(&config, &bus) != ESP_OK) {
        return false;
    }
    uint8_t address = i2c_master_probe(bus, 0x14, I2C_TIMEOUT_MS) == ESP_OK ? 0x14 : 0x5D;
    if (!add_device(address, 400000, &gt911) || !add_device(0x44, 100000, &sht30)) {
        return false;
    }
    uint8_t config_version, refresh;
    if (!read_register(REG_CONFIG, &config_version, 1) ||
        !read_register(REG_REFRESH_RATE, &refresh, 1)) {
        return false;
    }
    // D'après la fiche du GT911, la période annoncée est de 5 + N ms.
    printf("TOUCH address 0x%02x, config 0x%02x, announced period %d ms\n", address,
           config_version, 5 + (refresh & 0x0f));
    samples = xQueueCreate(QUEUE_LENGTH, sizeof(touch_sample_t));
    return samples && xTaskCreatePinnedToCore(poll, "touch", 4096, NULL, 10, NULL, 1) == pdPASS;
}

bool touch_next(touch_sample_t *sample, int timeout_ms)
{
    if (xQueueReceive(samples, sample, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return false;
    }
    sample->x = calibration.x_scale * sample->x + calibration.x_offset;
    sample->y = calibration.y_scale * sample->y + calibration.y_offset;
    return true;
}

void touch_calibrate(const touch_calibration_t *new_calibration)
{
    calibration = new_calibration ? *new_calibration : identity;
}

bool touch_load_calibration(void)
{
    nvs_handle_t nvs;
    touch_calibration_t stored;
    size_t size = sizeof(stored);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return false;
    }
    bool ok = nvs_get_blob(nvs, NVS_KEY, &stored, &size) == ESP_OK && size == sizeof(stored);
    nvs_close(nvs);
    if (ok) {
        calibration = stored;
    }
    return ok;
}

bool touch_save_calibration(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) {
        return false;
    }
    bool ok = nvs_set_blob(nvs, NVS_KEY, &calibration, sizeof(calibration)) == ESP_OK &&
              nvs_commit(nvs) == ESP_OK;
    nvs_close(nvs);
    return ok;
}

void touch_flush(void)
{
    xQueueReset(samples);
}

bool touch_read_temperature(float *celsius)
{
    uint8_t measure[] = {0x24, 0x00};  // Une mesure, haute répétabilité.
    uint8_t data[6];
    if (i2c_master_transmit(sht30, measure, sizeof(measure), I2C_TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    vTaskDelay(pdMS_TO_TICKS(20));  // 15 ms au plus d'après la fiche technique.
    if (i2c_master_receive(sht30, data, sizeof(data), I2C_TIMEOUT_MS) != ESP_OK) {
        return false;
    }
    *celsius = -45.0f + 175.0f * (data[0] << 8 | data[1]) / 65535.0f;
    return true;
}
