// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire : dérive de l'horloge RTC externe (BM8563) du M5Paper v1.1. Le déroulé est dans
// README.md. L'horloge RTC n'est réglée qu'une fois, au début. Le Mac la compare ensuite à la sienne.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/uart.h"
#include "epd.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "text.h"

// Broches et adresses du M5Paper v1.1.
#define PIN_MAIN_POWER GPIO_NUM_2
#define PIN_SDA GPIO_NUM_21
#define PIN_SCL GPIO_NUM_22
#define BATTERY_CHANNEL ADC_CHANNEL_7  // GPIO35, à travers un pont qui divise par deux.
#define RTC_ADDRESS 0x51
#define SENSOR_ADDRESS 0x44  // SHT30

// Registres du BM8563.
#define REG_CONTROL_2 0x01
#define REG_SECONDS 0x02
#define REG_TIMER_CONTROL 0x0E
#define CONTROL_2_TIE 0x01  // Le minuteur tire la broche INT, qui rallume le M5Paper.
#define CONTROL_2_TF 0x04   // Le minuteur a fini.
#define SECONDS_VL 0x80     // L'alimentation a trop baissé : l'heure n'est plus fiable.
#define TIMER_PER_MINUTE 0x83

// Réglages.
#define PERIOD_MINUTES 30
#define MAX_RECORDS 200
#define POWER_OFF_MS 1000    // Au-delà, le M5Paper est alimenté en USB et ne s'éteint pas.
#define QUIET_MS 60000       // Sans commande, retour à la veille profonde.
#define I2C_TIMEOUT_MS 50
#define NVS_NAMESPACE "rtc_drift"
#define LINE_COUNT 5
#define TEXT_SCALE 5
#define LINE_HEIGHT 80

typedef enum { MODE_IDLE, MODE_OFF, MODE_SLEEP } trial_mode_t;

typedef enum { CAUSE_START, CAUSE_ALARM, CAUSE_SLEEP, CAUSE_OTHER } cause_t;

// Un relevé tient dans un entier de 64 bits, soit une seule case de la flash.
typedef union {
    struct {
        uint32_t time;          // Heure de l'horloge RTC, en secondes Unix.
        int16_t centidegrees;   // INT16_MIN : capteur sans réponse.
        uint16_t battery : 13;  // mV
        uint16_t cause : 2;
        uint16_t unreliable : 1;
    };
    uint64_t raw;
} record_t;
_Static_assert(sizeof(record_t) == sizeof(uint64_t), "un relevé = une case");

static nvs_handle_t storage;
static i2c_master_dev_handle_t rtc, sensor;

static void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

// Horloge RTC -----------------------------------------------------------------------------

static bool rtc_read(uint8_t reg, uint8_t *data, size_t size)
{
    return i2c_master_transmit_receive(rtc, &reg, 1, data, size, I2C_TIMEOUT_MS) == ESP_OK;
}

static bool rtc_write(uint8_t reg, const uint8_t *data, size_t size)
{
    uint8_t buffer[8] = {reg};
    if (size >= sizeof(buffer)) {
        return false;
    }
    memcpy(buffer + 1, data, size);
    return i2c_master_transmit(rtc, buffer, size + 1, I2C_TIMEOUT_MS) == ESP_OK;
}

static int from_bcd(uint8_t value)
{
    return (value >> 4) * 10 + (value & 0x0F);
}

static uint8_t to_bcd(int value)
{
    return value / 10 << 4 | value % 10;
}

// L'horloge RTC est réglée en UTC. Le fuseau du firmware n'est pas réglé : mktime calcule en UTC.
static bool rtc_get(uint32_t *seconds, bool *unreliable)
{
    uint8_t data[7];
    if (!rtc_read(REG_SECONDS, data, sizeof(data))) {
        return false;
    }
    struct tm date = {
        .tm_sec = from_bcd(data[0] & 0x7F),
        .tm_min = from_bcd(data[1] & 0x7F),
        .tm_hour = from_bcd(data[2] & 0x3F),
        .tm_mday = from_bcd(data[3] & 0x3F),
        .tm_mon = from_bcd(data[5] & 0x1F) - 1,
        .tm_year = from_bcd(data[6]) + 100,
    };
    *seconds = (uint32_t)mktime(&date);
    *unreliable = data[0] & SECONDS_VL;
    return true;
}

static bool rtc_set(uint32_t seconds)
{
    const time_t time = seconds;
    struct tm date;
    gmtime_r(&time, &date);
    const uint8_t data[7] = {to_bcd(date.tm_sec),  to_bcd(date.tm_min),     to_bcd(date.tm_hour),
                             to_bcd(date.tm_mday), date.tm_wday,            to_bcd(date.tm_mon + 1),
                             to_bcd(date.tm_year % 100)};
    return rtc_write(REG_SECONDS, data, sizeof(data));
}

// Tant que le drapeau n'est pas effacé, la broche INT maintient le M5Paper allumé.
static bool rtc_clear_alarm(void)
{
    return rtc_write(REG_CONTROL_2, &(uint8_t){CONTROL_2_TIE}, 1);
}

static bool rtc_start_alarm(void)
{
    return rtc_clear_alarm() &&
           rtc_write(REG_TIMER_CONTROL, (uint8_t[]){TIMER_PER_MINUTE, PERIOD_MINUTES}, 2);
}

static bool rtc_stop_alarm(void)
{
    return rtc_write(REG_TIMER_CONTROL, &(uint8_t){0x03}, 1) &&
           rtc_write(REG_CONTROL_2, &(uint8_t){0}, 1);
}

static bool rtc_alarm_rang(void)
{
    uint8_t control = 0;
    return rtc_read(REG_CONTROL_2, &control, 1) && (control & CONTROL_2_TF);
}

// Relevés ---------------------------------------------------------------------------------

static int16_t read_centidegrees(void)
{
    const uint8_t command[] = {0x24, 0x00};  // Mesure unique, la plus précise : 15 ms.
    uint8_t data[6];
    if (i2c_master_transmit(sensor, command, sizeof(command), I2C_TIMEOUT_MS) != ESP_OK) {
        return INT16_MIN;
    }
    wait_ms(20);
    if (i2c_master_receive(sensor, data, sizeof(data), I2C_TIMEOUT_MS) != ESP_OK) {
        return INT16_MIN;
    }
    return -4500 + (int32_t)(data[0] << 8 | data[1]) * 17500 / 65535;
}

static int read_battery(void)
{
    adc_oneshot_unit_handle_t unit;
    adc_cali_handle_t scale;
    const adc_oneshot_unit_init_cfg_t unit_config = {.unit_id = ADC_UNIT_1};
    const adc_oneshot_chan_cfg_t channel = {.atten = ADC_ATTEN_DB_12,
                                            .bitwidth = ADC_BITWIDTH_DEFAULT};
    const adc_cali_line_fitting_config_t line = {.unit_id = ADC_UNIT_1,
                                                 .atten = ADC_ATTEN_DB_12,
                                                 .bitwidth = ADC_BITWIDTH_DEFAULT};
    int sum = 0;
    if (adc_oneshot_new_unit(&unit_config, &unit) != ESP_OK) {
        return 0;
    }
    if (adc_oneshot_config_channel(unit, BATTERY_CHANNEL, &channel) == ESP_OK &&
        adc_cali_create_scheme_line_fitting(&line, &scale) == ESP_OK) {
        for (int i = 0; i < 16; i++) {
            int millivolts = 0;
            adc_oneshot_get_calibrated_result(unit, scale, BATTERY_CHANNEL, &millivolts);
            sum += millivolts;
        }
        adc_cali_delete_scheme_line_fitting(scale);
    }
    adc_oneshot_del_unit(unit);
    return sum * 2 / 16;
}

static int32_t load(const char *key)
{
    int32_t value = 0;
    nvs_get_i32(storage, key, &value);
    return value;
}

static void save(const char *key, int32_t value)
{
    if (nvs_set_i32(storage, key, value) != ESP_OK || nvs_commit(storage) != ESP_OK) {
        printf("ERREUR écriture en flash impossible\n");
    }
}

static void add_record(cause_t cause)
{
    int32_t count = load("count");
    uint32_t now;
    bool unreliable;
    if (count >= MAX_RECORDS || !rtc_get(&now, &unreliable)) {
        printf("ERREUR relevé impossible\n");
        return;
    }
    const record_t record = {.time = now,
                             .centidegrees = read_centidegrees(),
                             .battery = read_battery(),
                             .cause = cause,
                             .unreliable = unreliable};
    char key[16];
    snprintf(key, sizeof(key), "r%" PRId32, count);
    if (nvs_set_u64(storage, key, record.raw) == ESP_OK) {
        save("count", count + 1);
    }
}

static void print_records(void)
{
    static const char *const CAUSES[] = {"depart", "alarme", "veille", "autre"};
    int32_t count = load("count");
    printf("RELEVES %" PRId32 "\n", count);
    for (int32_t i = 0; i < count; i++) {
        char key[16];
        record_t record;
        snprintf(key, sizeof(key), "r%" PRId32, i);
        if (nvs_get_u64(storage, key, &record.raw) == ESP_OK) {
            printf("RELEVE %" PRId32 " %" PRIu32 " %.2f %d %s %s\n", i, record.time,
                   record.centidegrees / 100.0, record.battery, CAUSES[record.cause],
                   record.unreliable ? "heure_non_fiable" : "ok");
        }
    }
    printf("FIN\n");
}

// Écran -----------------------------------------------------------------------------------

static uint8_t shade(int x, int y, const void *context)
{
    const char *const *lines = context;
    int line = y / LINE_HEIGHT - 1;
    if (line < 0 || line >= LINE_COUNT || lines[line] == NULL) {
        return EPD_WHITE;
    }
    return text_ink(lines[line], TEXT_SCALE, x - 20, y % LINE_HEIGHT) ? EPD_BLACK : EPD_WHITE;
}

// Un écran en panne n'arrête pas l'essai.
static void show(const char *a, const char *b, const char *c, const char *d)
{
    const char *const lines[LINE_COUNT] = {"HORLOGE DU M5PAPER", a, b, c, d};
    const epd_rect_t all = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    if (!epd_init() || !epd_start(all, EPD_MODE_INIT) || !epd_wait_idle() ||
        !epd_load(all, shade, lines) || !epd_start(all, EPD_MODE_GC16) || !epd_wait_idle()) {
        printf("ATTENTION écran sans réponse\n");
    }
}

// Repos -----------------------------------------------------------------------------------

// G2 à 0 coupe l'alimentation, sauf en USB : la fonction revient alors, et débrancher suffira à éteindre.
static void power_off(void)
{
    fflush(stdout);
    gpio_set_level(PIN_MAIN_POWER, 0);
    wait_ms(POWER_OFF_MS);
}

static void deep_sleep(void)
{
    printf("VEILLE\n");
    fflush(stdout);
    uart_wait_tx_done(UART_NUM_0, pdMS_TO_TICKS(100));
    gpio_set_level(PIN_MAIN_POWER, 1);
    ESP_ERROR_CHECK(gpio_hold_en(PIN_MAIN_POWER));
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(PERIOD_MINUTES * 60 * 1000000ULL));
    esp_deep_sleep_start();
}

// Commandes -------------------------------------------------------------------------------

static void run_command(char *line)
{
    bool done = true;
    if (strncmp(line, "set ", 4) == 0) {
        done = rtc_set(strtoul(line + 4, NULL, 10));
    } else if (strcmp(line, "off") == 0) {
        done = nvs_erase_all(storage) == ESP_OK && rtc_start_alarm();
        if (done) {
            show("ESSAI EN COURS - 24 HEURES", "1 - DEBRANCHER LE CABLE USB", "2 - NE PLUS Y TOUCHER",
                 "3 - REBRANCHER DEMAIN");
            save("mode", MODE_OFF);
            add_record(CAUSE_START);
            gpio_set_level(PIN_MAIN_POWER, 0);
        }
    } else if (strcmp(line, "sleep") == 0) {
        done = rtc_stop_alarm();
        if (done) {
            show("ESSAI EN COURS - VEILLE", "LAISSER LE CABLE BRANCHE", NULL, NULL);
            save("mode", MODE_SLEEP);
            add_record(CAUSE_START);
            deep_sleep();
        }
    } else if (strcmp(line, "stop") == 0) {
        done = rtc_stop_alarm();
        save("mode", MODE_IDLE);
        show("ESSAI FINI", NULL, NULL, NULL);
        gpio_set_level(PIN_MAIN_POWER, 0);  // S'éteint au débranchement.
    } else if (strcmp(line, "log") == 0) {
        print_records();
    } else {
        done = false;
    }
    printf("%s %s\n", done ? "FAIT" : "ERREUR", line);
}

// Annonce chaque changement de seconde de l'horloge RTC. Le Mac note l'heure où il reçoit la ligne.
static void run_console(void)
{
    char line[32];
    size_t length = 0;
    uint32_t last = 0;
    int64_t last_command = esp_timer_get_time();
    while (load("mode") != MODE_SLEEP || esp_timer_get_time() - last_command < QUIET_MS * 1000LL) {
        for (int i = 0; i < 500; i++) {
            uint32_t now;
            bool unreliable;
            uint8_t character;
            if (rtc_get(&now, &unreliable) && now != last) {
                if (last != 0) {
                    printf("SECONDE %" PRIu32 " %s\n", now, unreliable ? "heure_non_fiable" : "ok");
                }
                last = now;
            }
            while (uart_read_bytes(UART_NUM_0, &character, 1, 0) == 1) {
                if (character == '\n') {
                    line[length] = '\0';
                    length = 0;
                    run_command(line);
                    last_command = esp_timer_get_time();
                    last = 0;  // La commande a duré : la seconde suivante n'est pas un changement vu.
                } else if (length < sizeof(line) - 1) {
                    line[length++] = character;
                }
            }
            wait_ms(1);
        }
        // Le minuteur sonne aussi en USB. Sans effacement, il empêcherait l'extinction au débranchement.
        if (rtc_alarm_rang()) {
            rtc_clear_alarm();
        }
    }
    deep_sleep();
}

static esp_err_t init_i2c(void)
{
    i2c_master_bus_handle_t bus;
    const i2c_master_bus_config_t bus_config = {.i2c_port = I2C_NUM_0,
                                                .sda_io_num = PIN_SDA,
                                                .scl_io_num = PIN_SCL,
                                                .clk_source = I2C_CLK_SRC_DEFAULT,
                                                .glitch_ignore_cnt = 7,
                                                .flags.enable_internal_pullup = true};
    const i2c_device_config_t rtc_config = {.device_address = RTC_ADDRESS, .scl_speed_hz = 400000};
    const i2c_device_config_t sensor_config = {.device_address = SENSOR_ADDRESS,
                                               .scl_speed_hz = 400000};
    esp_err_t error = i2c_new_master_bus(&bus_config, &bus);
    if (error == ESP_OK) error = i2c_master_bus_add_device(bus, &rtc_config, &rtc);
    if (error == ESP_OK) error = i2c_master_bus_add_device(bus, &sensor_config, &sensor);
    return error;
}

void app_main(void)
{
    // Niveau avant direction, puis fin du maintien posé avant la veille.
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_set_direction(PIN_MAIN_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_hold_dis(PIN_MAIN_POWER);
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_0, 256, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(init_i2c());
    // Jamais d'effacement : la flash contient aussi la calibration du toucher.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage));

    trial_mode_t mode = load("mode");
    bool alarm = rtc_alarm_rang();
    if (mode == MODE_SLEEP && esp_reset_reason() == ESP_RST_DEEPSLEEP) {
        add_record(CAUSE_SLEEP);
        deep_sleep();
    }
    if (mode == MODE_OFF) {
        add_record(alarm ? CAUSE_ALARM : CAUSE_OTHER);
        if (!rtc_clear_alarm()) {
            printf("ERREUR alarme non effacée\n");
        }
        power_off();
    }
    printf("PRET rtc_drift, mode %d\n", mode);
    run_console();
}
