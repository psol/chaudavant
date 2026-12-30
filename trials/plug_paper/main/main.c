// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #11. Le déroulé est dans README.md. Chaque session se fait après
// une veille profonde : le M5Paper redémarre et se reconnecte, comme le fera le produit.
#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/time.h>

#include "driver/gpio.h"
#include "epd.h"
#include "esp_attr.h"
#include "esp_sleep.h"
#include "esp_system.h"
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
#define PIN_WHEEL_PREVIOUS GPIO_NUM_37
#define PIN_WHEEL_PRESS GPIO_NUM_38
#define PIN_WHEEL_NEXT GPIO_NUM_39

// Réglages.
#define SCAN_MS 10000
#define WHEEL_POLL_MS 15
#define LINE_COUNT 5
#define TEXT_SCALE 5
#define LINE_HEIGHT 80
#define NVS_NAMESPACE "plug_paper"

// Conservés en veille profonde, remis à zéro par tout autre redémarrage.
static RTC_DATA_ATTR trial_state_t state;
static RTC_DATA_ATTR int32_t awake_total_ms, awake_max_ms, awake_count;
static RTC_DATA_ATTR uint32_t heap_minimum;

static nvs_handle_t storage;

static int64_t now_ms(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return (int64_t)now.tv_sec * 1000 + now.tv_usec / 1000;
}

static void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms) + 1);
}

static void say(const char *format, ...)
{
    int64_t now = now_ms() / 1000;
    printf("[%02d:%02d] ", (int)(now / 60), (int)(now % 60));
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
    printf("\n");
}

static const trial_port_t PORT = {.now_ms = now_ms, .wait_ms = wait_ms, .say = say};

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
static void show(const char *a, const char *b, const char *c, const char *d, const char *e)
{
    const char *const lines[LINE_COUNT] = {a, b, c, d, e};
    const epd_rect_t all = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    if (!epd_init() || !epd_start(all, EPD_MODE_INIT) || !epd_wait_idle() ||
        !epd_load(all, shade, lines) || !epd_start(all, EPD_MODE_GC16) || !epd_wait_idle()) {
        say("Écran sans réponse");
    }
}

// Molette ---------------------------------------------------------------------------------

// Attend un appui, sans limite. false : la molette a été tournée.
static bool wait_wheel(void)
{
    static const gpio_num_t PINS[] = {PIN_WHEEL_PRESS, PIN_WHEEL_PREVIOUS, PIN_WHEEL_NEXT};
    int last = -1;
    while (true) {
        int active = -1;
        for (int i = 0; i < 3; i++) {
            if (gpio_get_level(PINS[i]) == 0) {
                active = i;
            }
        }
        if (active >= 0 && active == last) {
            while (gpio_get_level(PINS[active]) == 0) {
                wait_ms(WHEEL_POLL_MS);
            }
            return active == 0;
        }
        last = active;
        wait_ms(WHEEL_POLL_MS);
    }
}

// Essai -----------------------------------------------------------------------------------

// L'étape en cours est en flash : un redémarrage imprévu se voit au démarrage suivant.
static void save_step(int32_t step)
{
    if (nvs_set_i32(storage, "step", step) != ESP_OK || nvs_commit(storage) != ESP_OK) {
        say("Écriture en flash impossible");
    }
}

static void sleep_for(int64_t ms)
{
    say("Veille profonde, %" PRId64 " s", ms / 1000);
    fflush(stdout);
    // Sur batterie, G2 maintient l'alimentation.
    ESP_ERROR_CHECK(gpio_hold_en(PIN_MAIN_POWER));
    ESP_ERROR_CHECK(esp_sleep_enable_timer_wakeup(ms * 1000 + 1000));
    esp_deep_sleep_start();
}

static void finish(void)
{
    char result[200];
    snprintf(result, sizeof(result),
             "%s : %d étapes, %d échecs, %d connexions reprises, %" PRId32
             " ms éveillé en moyenne, %" PRId32 " ms au plus, mémoire libre au moins %" PRIu32
             " octets",
             state.failures ? "ÉCHEC" : "OK", state.checks, state.failures, state.retries,
             awake_count ? awake_total_ms / awake_count : 0, awake_max_ms, heap_minimum);
    say("=== Essai fini. %s", result);
    if (nvs_set_str(storage, "result", result) != ESP_OK || nvs_commit(storage) != ESP_OK) {
        say("Écriture en flash impossible");
    }
    save_step(-1);
    char counts[32];
    snprintf(counts, sizeof(counts), "%d ETAPES - %d ECHECS", state.checks, state.failures);
    show("BLUETOOTH DU M5PAPER", state.failures ? "ESSAI FINI - ECHEC" : "ESSAI FINI - REUSSI",
         counts, NULL, "MOLETTE - RECOMMENCER");
}

static void run_session(void)
{
    int64_t pause = trial_step(&state);
    int32_t awake = esp_timer_get_time() / 1000;
    uint32_t heap = esp_get_minimum_free_heap_size();
    awake_total_ms += awake;
    awake_count++;
    awake_max_ms = awake > awake_max_ms ? awake : awake_max_ms;
    heap_minimum = heap_minimum == 0 || heap < heap_minimum ? heap : heap_minimum;
    say("Éveillé %" PRId32 " ms, mémoire libre au moins %" PRIu32 " octets", awake, heap);
    if (pause >= 0) {
        save_step(state.step);
        sleep_for(pause);
    }
    finish();
}

static plug_advert_t best;

static void on_advert(const plug_advert_t *advert)
{
    if (best.rssi == 0 || advert->rssi > best.rssi) {
        best = *advert;
    }
}

static bool find_plug(void)
{
    memset(&best, 0, sizeof(best));
    if (plug_link_scan(SCAN_MS, on_advert) != ESP_OK || best.rssi == 0) {
        say("Aucune prise trouvée : ÉCHEC");
        return false;
    }
    say("Prise trouvée : %s, %d dBm", best.name[0] ? best.name : "sans nom", best.rssi);
    return true;
}

// Le seul moment où il faut quelqu'un.
static void start_trial(void)
{
    while (true) {
        wait_wheel();
        show("BLUETOOTH DU M5PAPER", "CONNEXION A LA PRISE...", NULL, NULL, NULL);
        if (!find_plug() || !trial_begin(&state, &best.address)) {
            show("BLUETOOTH DU M5PAPER", "ECHEC - PRISE SANS REPONSE", NULL, NULL,
                 "MOLETTE - RECOMMENCER");
            continue;
        }
        say(">>> La lampe est-elle allumée ? Oui : appuyer sur la molette. Non : la tourner");
        show("LA LAMPE EST-ELLE ALLUMEE", NULL, "OUI - APPUYER SUR LA MOLETTE",
             "NON - TOURNER LA MOLETTE", NULL);
        if (wait_wheel()) {
            break;
        }
        say("Lampe éteinte alors que la prise s'annonce allumée : ÉCHEC");
        trial_clean(&state);
        show("BLUETOOTH DU M5PAPER", "ECHEC - LAMPE ETEINTE", NULL, NULL, "MOLETTE - RECOMMENCER");
    }
    say("Lampe allumée, confirmé. La suite est automatique");
    awake_total_ms = awake_max_ms = awake_count = 0;
    heap_minimum = 0;
    save_step(0);
    show("BLUETOOTH DU M5PAPER", "ESSAI EN COURS - 45 MINUTES", "PLUS RIEN A FAIRE",
         "LAISSER LA PRISE BRANCHEE", NULL);
    sleep_for(0);
}

static void show_previous(void)
{
    char result[200];
    size_t size = sizeof(result);
    int32_t step = -1;
    nvs_get_i32(storage, "step", &step);
    if (step >= 0) {
        say("ÉCHEC : redémarrage imprévu à l'étape %" PRId32 " sur %d, raison %d", step + 1,
            trial_step_count(), esp_reset_reason());
        save_step(-1);
        show("BLUETOOTH DU M5PAPER", "ECHEC - REDEMARRAGE IMPREVU", NULL, NULL,
             "MOLETTE - RECOMMENCER");
        return;
    }
    if (nvs_get_str(storage, "result", result, &size) == ESP_OK) {
        say("Dernier essai : %s", result);
    }
    show("BLUETOOTH DU M5PAPER", "BRANCHER LA LAMPE SUR LA PRISE", NULL, NULL,
         "MOLETTE - COMMENCER");
}

void app_main(void)
{
    // Niveau avant direction, puis fin du maintien posé avant la veille.
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_set_direction(PIN_MAIN_POWER, GPIO_MODE_OUTPUT);
    gpio_set_level(PIN_MAIN_POWER, 1);
    gpio_hold_dis(PIN_MAIN_POWER);
    const gpio_config_t wheel = {
        .pin_bit_mask = BIT64(PIN_WHEEL_PREVIOUS) | BIT64(PIN_WHEEL_PRESS) | BIT64(PIN_WHEEL_NEXT),
        .mode = GPIO_MODE_INPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&wheel));

    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    ESP_ERROR_CHECK(error);
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage));
    ESP_ERROR_CHECK(plug_link_init());
    trial_init(&PORT);

    if (esp_reset_reason() == ESP_RST_DEEPSLEEP) {
        run_session();
    } else {
        say("Prêt : plug_paper");
        show_previous();
    }
    start_trial();
}
