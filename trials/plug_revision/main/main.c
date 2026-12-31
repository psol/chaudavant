// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #22. Le déroulé est dans README.md.
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "epd.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "plug_link.h"
#include "text.h"
#include "trial.h"

// Broches du M5Paper v1.1.
#define PIN_MAIN_POWER GPIO_NUM_2
#define PIN_WHEEL_PRESS GPIO_NUM_38

// Réglages.
#define SCAN_MS 10000
#define WHEEL_POLL_MS 15
#define LINE_COUNT 5
#define TEXT_SCALE 5
#define LINE_HEIGHT 80
#define TITLE "COMPTEUR DE LA PRISE"
#define NVS_NAMESPACE "plug_revision"
#define REPORT_CHUNK 1900
#define REPORT_CHUNKS 6

// Le journal est aussi gardé en flash : il se relit au démarrage, même si le Mac n'écoutait pas.
static char report[REPORT_CHUNK * REPORT_CHUNKS];
static size_t report_length;
static nvs_handle_t storage;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms) + 1);
}

static void say(const char *format, ...)
{
    static char line[900];
    int64_t now = now_ms() / 1000;
    int length = snprintf(line, sizeof(line), "[%02d:%02d] ", (int)(now / 60), (int)(now % 60));
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line + length, sizeof(line) - length, format, arguments);
    va_end(arguments);
    printf("%s\n", line);
    size_t size = strlen(line);
    if (report_length + size + 2 < sizeof(report)) {
        memcpy(report + report_length, line, size);
        report_length += size;
        report[report_length++] = '\n';
        report[report_length] = '\0';
    }
}

static void save_report(void)
{
    esp_err_t error = ESP_OK;
    for (int i = 0; i < REPORT_CHUNKS && error == ESP_OK; i++) {
        char key[8];
        snprintf(key, sizeof(key), "log%d", i);
        error = nvs_set_blob(storage, key, report + i * REPORT_CHUNK, REPORT_CHUNK);
    }
    if (error != ESP_OK || nvs_commit(storage) != ESP_OK) {
        printf("Journal non gardé en flash\n");
    }
}

static void print_previous(void)
{
    for (int i = 0; i < REPORT_CHUNKS; i++) {
        char key[8];
        size_t size = REPORT_CHUNK;
        snprintf(key, sizeof(key), "log%d", i);
        if (nvs_get_blob(storage, key, report + i * REPORT_CHUNK, &size) != ESP_OK) {
            report[0] = '\0';
            return;
        }
    }
    report[sizeof(report) - 1] = '\0';
    printf("=== Journal du dernier essai\n%s=== Fin du journal\n", report);
    report[0] = '\0';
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

// 31 caractères par ligne : majuscules sans accent, chiffres, point, tiret et barre. Un écran en
// panne n'arrête pas l'essai.
static void show_lines(const char *a, const char *b, const char *c)
{
    const char *const lines[LINE_COUNT] = {TITLE, NULL, a, b, c};
    const epd_rect_t all = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    if (!epd_init() || !epd_start(all, EPD_MODE_INIT) || !epd_wait_idle() ||
        !epd_load(all, shade, lines) || !epd_start(all, EPD_MODE_GC16) || !epd_wait_idle()) {
        printf("Écran sans réponse\n");
    }
}

static void show(const char *first, const char *second)
{
    show_lines(first, second, NULL);
}

static const trial_port_t PORT = {.now_ms = now_ms, .wait_ms = wait_ms, .say = say, .show = show};

// Essai -----------------------------------------------------------------------------------

static void wait_wheel(void)
{
    while (gpio_get_level(PIN_WHEEL_PRESS) != 0) {
        wait_ms(WHEEL_POLL_MS);
    }
    while (gpio_get_level(PIN_WHEEL_PRESS) == 0) {
        wait_ms(WHEEL_POLL_MS);
    }
}

static plug_advert_t best;

static void on_advert(const plug_advert_t *advert)
{
#ifdef PLUG_ADDRESS
    // Les autres prises ne sont jamais contactées. NimBLE donne l'octet de poids faible en premier.
    uint64_t value = 0;
    for (int i = 5; i >= 0; i--) {
        value = value << 8 | advert->address.value[i];
    }
    if (value != PLUG_ADDRESS) {
        return;
    }
#endif
    if (best.rssi == 0 || advert->rssi > best.rssi) {
        best = *advert;
    }
}

static void run_trial(bool by_hand)
{
    report_length = 0;
    show("RECHERCHE DE LA PRISE...", NULL);
    memset(&best, 0, sizeof(best));
    if (plug_link_scan(SCAN_MS, on_advert) != ESP_OK || best.rssi == 0) {
        say("Aucune prise trouvée");
        show_lines("AUCUNE PRISE TROUVEE", NULL, "MOLETTE - RECOMMENCER");
        return;
    }
    say("Prise trouvée, %d dBm", best.rssi);
    trial_result_t result;
    bool complete = trial_run(&PORT, &best.address, by_hand, &result);
    say("=== Essai %s : %d vérifications, %d écarts", complete ? "fini" : "INTERROMPU", result.checks,
        result.failures);
    save_report();
    char counts[32];
    snprintf(counts, sizeof(counts), "%d POINTS - %d ECARTS", result.checks, result.failures);
    show_lines(complete ? "ESSAI FINI" : "ESSAI INTERROMPU", counts, "MOLETTE - RECOMMENCER");
}

void app_main(void)
{
    // Sur batterie, G2 maintient l'alimentation.
    gpio_hold_dis(PIN_MAIN_POWER);
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_set_direction(PIN_MAIN_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_MAIN_POWER, 1);
    const gpio_config_t wheel = {.pin_bit_mask = BIT64(PIN_WHEEL_PRESS), .mode = GPIO_MODE_INPUT};
    ESP_ERROR_CHECK(gpio_config(&wheel));

    // Pas d'effacement en cas d'erreur : la NVS contient la calibration du toucher.
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage));
    ESP_ERROR_CHECK(plug_link_init());
    print_previous();
    printf("Prêt : plug_revision\n");
    show_lines("RIEN A BRANCHER SUR LA PRISE", NULL, "MOLETTE - COMMENCER");
#ifdef AUTO_START
    run_trial(false);
#endif
    while (true) {
        wait_wheel();
        run_trial(true);
    }
}
