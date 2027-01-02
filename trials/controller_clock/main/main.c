// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #16, piloté par la console série. Le déroulé est dans README.md.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

#include "clock_check.h"
#include "controller_clock.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_attr.h"
#include "esp_console.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "local_time.h"
#include "network_command.h"
#include "nvs_flash.h"
#include "rtc_registers.h"

// Broches et adresses du M5Paper v1.1.
#define PIN_MAIN_POWER GPIO_NUM_2
#define PIN_SDA GPIO_NUM_21
#define PIN_SCL GPIO_NUM_22
#define RTC_ADDRESS 0x51
#define RTC_REGISTER_SECONDS 0x02

// Conservé en veille profonde seulement. Le produit l'enregistrera en flash.
static RTC_DATA_ATTR clock_record_t record;
static i2c_master_bus_handle_t bus; // NULL sur le Metro.

static void print_clock(void)
{
    int64_t utc = controller_clock_now();
    local_time_t local = local_from_utc(utc);
    printf("HEURE %" PRId64 " %02d:%02d:%02d, %s, %s, lecture %s\n", utc, local.second / 3600,
           local.second / 60 % 60, local.second % 60, record.known ? "connue" : "inconnue",
           clock_is_verified(&record, utc) ? "vérifiée" : "non vérifiée",
           clock_reading_is_due(&record, utc) ? "à faire" : "inutile");
}

static server_reading_t read_server(void)
{
    int64_t start = esp_timer_get_time();
    server_reading_t reading = controller_clock_read_server();
    clock_record_reading(&record, reading.result == NETWORK_OK, reading.time);
    printf("LECTURE résultat %d, correction %" PRId64 " s, durée %" PRId64 " ms, mémoire libre au moins %" PRIu32
           " octets\n",
           reading.result, reading.correction, (esp_timer_get_time() - start) / 1000,
           esp_get_minimum_free_heap_size());
    return reading;
}

// Sans boucle principale, rien n'est à retenir pendant la saisie.
static bool start_mode(void)
{
    return true;
}

static void end_mode(void)
{
}

static int cmd_read(int argc, char **argv)
{
    read_server();
    print_clock();
    return 0;
}

static int cmd_clock(int argc, char **argv)
{
    print_clock();
    return 0;
}

// Dérègle aussi l'horloge RTC. Le composant ne sait pas le faire : le produit n'en a pas besoin.
static int cmd_shift(int argc, char **argv)
{
    int64_t utc = controller_clock_now() + (argc > 1 ? atoi(argv[1]) : 0);
    settimeofday(&(struct timeval){.tv_sec = utc}, NULL);
    if (bus != NULL) {
        uint8_t message[1 + RTC_REGISTER_COUNT] = {RTC_REGISTER_SECONDS};
        rtc_registers_from_utc(utc, message + 1);
        i2c_master_dev_handle_t rtc;
        const i2c_device_config_t config = {.device_address = RTC_ADDRESS, .scl_speed_hz = 400000};
        ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &config, &rtc));
        ESP_ERROR_CHECK(i2c_master_transmit(rtc, message, sizeof(message), 50));
        ESP_ERROR_CHECK(i2c_master_bus_rm_device(rtc));
    }
    print_clock();
    return 0;
}

static int cmd_sleep(int argc, char **argv)
{
    int seconds = argc > 1 ? atoi(argv[1]) : 60;
    printf("VEILLE %d s\n", seconds);
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(100));
    if (bus != NULL) {
        ESP_ERROR_CHECK(gpio_hold_en(PIN_MAIN_POWER));
    }
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(seconds * 1000000LL));
    esp_deep_sleep_start();
}

static const esp_console_cmd_t COMMANDS[] = {
    {.command = "clock", .help = "Affiche l'heure et ce qu'elle vaut", .func = cmd_clock},
    {.command = "read", .help = "Lit le serveur de temps", .func = cmd_read},
    {.command = "shift", .help = "shift <secondes> : dérègle l'heure", .func = cmd_shift},
    {.command = "sleep", .help = "sleep <secondes> : veille profonde", .func = cmd_sleep},
};

#if CONFIG_IDF_TARGET_ESP32
static void start_board(void)
{
    // Niveau avant direction, puis fin du maintien posé avant la veille.
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_set_direction(PIN_MAIN_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_hold_dis(PIN_MAIN_POWER);
    const i2c_master_bus_config_t config = {.i2c_port = I2C_NUM_0,
                                            .sda_io_num = PIN_SDA,
                                            .scl_io_num = PIN_SCL,
                                            .clk_source = I2C_CLK_SRC_DEFAULT,
                                            .glitch_ignore_cnt = 7,
                                            .flags.enable_internal_pullup = true};
    ESP_ERROR_CHECK(i2c_new_master_bus(&config, &bus));
}
#endif

void app_main(void)
{
    // Jamais d'effacement : la flash du M5Paper contient aussi la calibration du toucher.
    ESP_ERROR_CHECK(nvs_flash_init());
    local_time_set_zone(TIMEZONE_PARIS);
#if CONFIG_IDF_TARGET_ESP32
    start_board();
#endif
    record.known = controller_clock_start(bus);

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    config.prompt = "clock>";
    config.task_stack_size = 8192;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    esp_console_dev_usb_serial_jtag_config_t device = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&device, &config, &repl));
#else
    esp_console_dev_uart_config_t device = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&device, &config, &repl));
#endif
    for (size_t i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&COMMANDS[i]));
    }
    ESP_ERROR_CHECK(network_command_register(&(network_command_functions_t){start_mode, end_mode, read_server}));
    printf("Prêt : controller_clock, redémarrage %d\n", esp_reset_reason());
    print_clock();
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
}
