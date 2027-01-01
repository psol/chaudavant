// SPDX-License-Identifier: MPL-2.0
// Le contrôleur tactile GT911.
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "paper_parts.h"

#define PIN_SDA GPIO_NUM_21
#define PIN_SCL GPIO_NUM_22
#define I2C_TIMEOUT_MS 50
#define POLL_MS 10 // Le GT911 donne une position toutes les 21 ms environ, voir specs/hardware.md.
#define NVS_NAMESPACE "touch"
#define NVS_KEY "calibration"

#define REG_STATUS 0x814E
#define REG_POINT 0x8150
#define STATUS_READY 0x80
#define STATUS_COUNT 0x0f // Nombre de doigts posés.

static const char TAG[] = "paper_touch";

// Dans le sens du panneau, en paysage. Mesurée en touchant des croix, par le firmware d'essai.
typedef struct {
    float x_scale, x_offset, y_scale, y_offset;
} calibration_t;

static calibration_t calibration = {1, 0, 1, 0};
static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t gt911;
static const paper_events_t *events;

static bool read_register(uint16_t address, uint8_t *data, int size)
{
    uint8_t bytes[] = {address >> 8, address & 0xff};
    return i2c_master_transmit_receive(gt911, bytes, sizeof(bytes), data, size, I2C_TIMEOUT_MS) == ESP_OK;
}

static bool clear_status(void)
{
    uint8_t bytes[] = {REG_STATUS >> 8, REG_STATUS & 0xff, 0};
    return i2c_master_transmit(gt911, bytes, sizeof(bytes), I2C_TIMEOUT_MS) == ESP_OK;
}

static void announce(const uint8_t point[4], bool moved)
{
    // En portrait, l'axe x du panneau descend le long de la page.
    float along = point[3] << 8 | point[2], across = PAPER_WIDTH - 1 - (point[1] << 8 | point[0]);
    int y = calibration.x_scale * along + calibration.x_offset;
    int x = PAPER_WIDTH - 1 - (int)(calibration.y_scale * across + calibration.y_offset);
    (moved ? events->moved : events->touched)(x, y, esp_timer_get_time() / 1000);
}

static void poll(void *context)
{
    (void)context;
    bool down = false;
    while (true) {
        uint8_t status, point[4];
        if (read_register(REG_STATUS, &status, 1) && (status & STATUS_READY)) {
            bool now_down = status & STATUS_COUNT;
            if (now_down && read_register(REG_POINT, point, sizeof(point))) {
                announce(point, down);
                down = true;
            } else if (!now_down && down) {
                down = false;
                events->lifted();
            }
            clear_status();
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

static void load_calibration(void)
{
    nvs_handle_t nvs;
    calibration_t stored;
    size_t size = sizeof(stored);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) == ESP_OK) {
        if (nvs_get_blob(nvs, NVS_KEY, &stored, &size) == ESP_OK && size == sizeof(stored)) {
            calibration = stored;
            ESP_LOGI(TAG, "Calibration loaded");
            nvs_close(nvs);
            return;
        }
        nvs_close(nvs);
    }
    ESP_LOGW(TAG, "No calibration");
}

bool paper_touch_start(const paper_events_t *paper_events)
{
    events = paper_events;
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
    // Il choisit l'une de ses deux adresses au démarrage.
    i2c_device_config_t device = {
        .device_address = i2c_master_probe(bus, 0x14, I2C_TIMEOUT_MS) == ESP_OK ? 0x14 : 0x5D,
        .scl_speed_hz = 400000,
    };
    uint8_t status;
    if (i2c_master_bus_add_device(bus, &device, &gt911) != ESP_OK || !read_register(REG_STATUS, &status, 1)) {
        ESP_LOGE(TAG, "No answer from the touch controller");
        return false;
    }
    load_calibration();
    return xTaskCreate(poll, "touch", 4096, NULL, 6, NULL) == pdPASS;
}
