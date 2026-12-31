// SPDX-License-Identifier: MPL-2.0
#include "network.h"

#include <string.h>
#include <sys/time.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "local_time.h"
#include "nvs.h"

#define NVS_NAMESPACE "network"
#define TIME_SERVER "pool.ntp.org"
#define JOIN_ATTEMPTS 3 // Un échec isolé est fréquent, même avec le bon mot de passe.

#define JOINED BIT0
#define NOT_JOINED BIT1
#define TIME_READ BIT2

static const char *TAG = "network";

static struct {
    bool initialized;
    EventGroupHandle_t events;
    bool joining;
    int attempts;
    network_result_t failure;
    int64_t clock_offset_us; // Heure du système moins esp_timer, avant la réponse du serveur.
    int64_t correction_ms;
} network;

// Enregistrement --------------------------------------------------------------------------

bool network_save(const char *name, const char *password)
{
    nvs_handle_t storage;
    if (strlen(name) >= NETWORK_NAME_SIZE || strlen(password) >= NETWORK_PASSWORD_SIZE ||
        nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage) != ESP_OK) {
        return false;
    }
    bool saved = nvs_set_str(storage, "name", name) == ESP_OK &&
                 nvs_set_str(storage, "password", password) == ESP_OK && nvs_commit(storage) == ESP_OK;
    nvs_close(storage);
    return saved;
}

static bool load(wifi_config_t *config)
{
    // Le nom et le mot de passe peuvent remplir leur champ, sans zéro final.
    char name[NETWORK_NAME_SIZE] = "", password[NETWORK_PASSWORD_SIZE] = "";
    size_t name_size = sizeof(name), password_size = sizeof(password);
    nvs_handle_t storage;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &storage) != ESP_OK) {
        return false;
    }
    bool found = nvs_get_str(storage, "name", name, &name_size) == ESP_OK &&
                 nvs_get_str(storage, "password", password, &password_size) == ESP_OK && name[0] != '\0';
    nvs_close(storage);
    memcpy(config->sta.ssid, name, sizeof(config->sta.ssid));
    memcpy(config->sta.password, password, sizeof(config->sta.password));
    memset(password, 0, sizeof(password));
    return found;
}

// Connexion -------------------------------------------------------------------------------

static network_result_t failure_from_reason(uint8_t reason)
{
    switch (reason) {
    case WIFI_REASON_NO_AP_FOUND:
        return NETWORK_NOT_FOUND;
    case WIFI_REASON_AUTH_FAIL:
    case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_HANDSHAKE_TIMEOUT:
    case WIFI_REASON_MIC_FAILURE:
    case WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD:
    case WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY:
        return NETWORK_REFUSED;
    default:
        return NETWORK_NOT_JOINED;
    }
}

static void on_event(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    if (base == IP_EVENT) {
        network.joining = false;
        xEventGroupSetBits(network.events, JOINED);
    } else if (id == WIFI_EVENT_STA_DISCONNECTED && network.joining) {
        const wifi_event_sta_disconnected_t *event = data;
        network.failure = failure_from_reason(event->reason);
        ESP_LOGW(TAG, "Connexion refusée, raison %d", event->reason);
        if (++network.attempts >= JOIN_ATTEMPTS || esp_wifi_connect() != ESP_OK) {
            network.joining = false;
            xEventGroupSetBits(network.events, NOT_JOINED);
        }
    }
}

static esp_err_t initialize(void)
{
    if (network.initialized) {
        return ESP_OK;
    }
    if (network.events == NULL) {
        network.events = xEventGroupCreate();
    }
    ESP_RETURN_ON_FALSE(network.events, ESP_ERR_NO_MEM, TAG, "événements");
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    esp_err_t error = esp_event_loop_create_default();
    ESP_RETURN_ON_FALSE(error == ESP_OK || error == ESP_ERR_INVALID_STATE, error, TAG, "boucle d'événements");
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta(), ESP_FAIL, TAG, "interface");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, on_event, NULL),
                        TAG, "déconnexion");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL), TAG,
                        "adresse");
    network.initialized = true;
    return ESP_OK;
}

static esp_err_t join(wifi_config_t *config)
{
    // Sans cela, la bibliothèque WiFi garderait sa propre copie du mot de passe en flash.
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "stockage");
    // Station seulement : aucun point d'accès, aucun serveur (SEC-02).
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, config), TAG, "configuration");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "démarrage");
    network.joining = true;
    network.attempts = 0;
    network.failure = NETWORK_NOT_JOINED;
    return esp_wifi_connect();
}

// Serveur de temps ------------------------------------------------------------------------

static int64_t microseconds(const struct timeval *time)
{
    return (int64_t)time->tv_sec * 1000000 + time->tv_usec;
}

// L'heure du système est déjà réglée.
static void on_time(struct timeval *time)
{
    int64_t previous_us = network.clock_offset_us + esp_timer_get_time();
    if (time->tv_sec < EARLIEST_UTC) {
        settimeofday(&(struct timeval){.tv_sec = previous_us / 1000000, .tv_usec = previous_us % 1000000},
                     NULL);
        return;
    }
    network.correction_ms = (microseconds(time) - previous_us) / 1000;
    xEventGroupSetBits(network.events, TIME_READ);
}

static network_result_t ask_server(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    network.clock_offset_us = microseconds(&now) - esp_timer_get_time();
    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG(TIME_SERVER);
    config.wait_for_sync = false;
    config.sync_cb = on_time;
    if (esp_netif_sntp_init(&config) != ESP_OK) {
        return NETWORK_FAILED;
    }
    EventBits_t bits =
        xEventGroupWaitBits(network.events, TIME_READ, pdFALSE, pdFALSE, pdMS_TO_TICKS(NETWORK_SERVER_MS));
    esp_netif_sntp_deinit();
    return bits & TIME_READ ? NETWORK_OK : NETWORK_SERVER_SILENT;
}

static network_result_t join_and_ask(wifi_config_t *config)
{
    xEventGroupClearBits(network.events, JOINED | NOT_JOINED | TIME_READ);
    if (join(config) != ESP_OK) {
        return NETWORK_FAILED;
    }
    EventBits_t bits = xEventGroupWaitBits(network.events, JOINED | NOT_JOINED, pdFALSE, pdFALSE,
                                           pdMS_TO_TICKS(NETWORK_JOIN_MS));
    return bits & JOINED ? ask_server() : network.failure;
}

network_result_t network_read_time(int64_t *correction_ms)
{
    wifi_config_t config = {0};
    if (!load(&config)) {
        return NETWORK_NOT_SET;
    }
    network_result_t result = NETWORK_FAILED;
    const wifi_init_config_t wifi = WIFI_INIT_CONFIG_DEFAULT();
    if (initialize() == ESP_OK && esp_wifi_init(&wifi) == ESP_OK) {
        result = join_and_ask(&config);
        network.joining = false;
        esp_wifi_stop();
        esp_wifi_deinit(); // Rend la mémoire, dont l'écran et le Bluetooth ont besoin.
    }
    memset(&config, 0, sizeof(config));
    if (result == NETWORK_OK) {
        *correction_ms = network.correction_ms;
    }
    return result;
}
