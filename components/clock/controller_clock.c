// SPDX-License-Identifier: MPL-2.0
#include "controller_clock.h"

#include <string.h>
#include <sys/time.h>

#include "esp_check.h"
#include "esp_log.h"
#include "local_time.h"
#include "rtc_registers.h"

#define RTC_ADDRESS 0x51
#define RTC_SPEED_HZ 400000
#define RTC_TIMEOUT_MS 50
#define REGISTER_CONTROL_1 0x00
#define REGISTER_SECONDS 0x02
#define CONTROL_1_STOP 0x20

static const char *TAG = "clock";

static i2c_master_dev_handle_t rtc; // NULL sans horloge RTC.

static esp_err_t rtc_write(uint8_t address, const uint8_t *data, size_t size)
{
    uint8_t message[1 + RTC_REGISTER_COUNT] = {address};
    memcpy(message + 1, data, size);
    return i2c_master_transmit(rtc, message, size + 1, RTC_TIMEOUT_MS);
}

static esp_err_t rtc_set(int64_t utc)
{
    uint8_t registers[RTC_REGISTER_COUNT];
    rtc_registers_from_utc(utc, registers);
    // Arrêtée pendant le réglage, l'horloge repart au début d'une seconde.
    ESP_RETURN_ON_ERROR(rtc_write(REGISTER_CONTROL_1, &(uint8_t){CONTROL_1_STOP}, 1), TAG, "arrêt");
    esp_err_t error = rtc_write(REGISTER_SECONDS, registers, sizeof(registers));
    esp_err_t restart = rtc_write(REGISTER_CONTROL_1, &(uint8_t){0}, 1);
    return error == ESP_OK ? restart : error;
}

static bool rtc_get(int64_t *utc)
{
    uint8_t registers[RTC_REGISTER_COUNT];
    esp_err_t error = i2c_master_transmit_receive(rtc, &(uint8_t){REGISTER_SECONDS}, 1, registers,
                                                  sizeof(registers), RTC_TIMEOUT_MS);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Horloge RTC sans réponse : %s", esp_err_to_name(error));
        return false;
    }
    return rtc_registers_to_utc(registers, utc);
}

bool controller_clock_start(i2c_master_bus_handle_t bus)
{
    if (bus == NULL) {
        return controller_clock_now() >= EARLIEST_UTC;
    }
    const i2c_device_config_t config = {.device_address = RTC_ADDRESS, .scl_speed_hz = RTC_SPEED_HZ};
    if (rtc == NULL && i2c_master_bus_add_device(bus, &config, &rtc) != ESP_OK) {
        rtc = NULL;
        return false;
    }
    int64_t utc;
    if (!rtc_get(&utc)) {
        return false;
    }
    settimeofday(&(struct timeval){.tv_sec = utc}, NULL);
    return true;
}

int64_t controller_clock_now(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec;
}

server_reading_t controller_clock_read_server(void)
{
    int64_t correction_ms = 0;
    server_reading_t reading = {.result = network_read_time(&correction_ms)};
    if (reading.result == NETWORK_OK) {
        reading.correction = (correction_ms + (correction_ms < 0 ? -500 : 500)) / 1000;
        struct timeval now;
        gettimeofday(&now, NULL);
        esp_err_t error = rtc == NULL ? ESP_OK : rtc_set(now.tv_sec + (now.tv_usec >= 500000));
        if (error != ESP_OK) {
            ESP_LOGE(TAG, "Horloge RTC non réglée : %s", esp_err_to_name(error));
        }
    }
    reading.time = controller_clock_now();
    return reading;
}
