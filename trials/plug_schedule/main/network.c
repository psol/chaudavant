// SPDX-License-Identifier: MPL-2.0
#include "network.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mdns.h"
#include "nvs.h"

static const char *TAG = "network";

#define NVS_NAMESPACE "network"
#define GUEST_NETWORK "chaudavant-essai"
#define HOST_NAME "chaudavant-banc"  // http://chaudavant-banc.local
#define TIME_SERVER "pool.ntp.org"
#define RETRY_US (15 * 1000 * 1000)  // Plus long qu'une tentative, pour ne pas l'interrompre.

static atomic_bool has_time, connected, has_guest;
static bool initialized;
static esp_netif_t *station;

static void on_event(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        connected = false;
    } else if (base == IP_EVENT && id == IP_EVENT_ASSIGNED_IP_TO_CLIENT) {
        has_guest = true;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        connected = true;
        network_print_state();
    }
}

// Réessaie sans fin. Relancer la connexion depuis l'événement de déconnexion ne suffit pas : si cet
// appel échoue, aucun autre événement n'arrive.
static void reconnect(void *argument)
{
    if (!connected) {
        esp_wifi_connect();
    }
}

static void on_time(struct timeval *now)
{
    has_time = true;
}

bool network_has_time(void)
{
    return has_time;
}

static void send_line(void *request, const char *line)
{
    httpd_resp_sendstr_chunk(request, line);
    httpd_resp_sendstr_chunk(request, "\n");
}

static esp_err_t on_get(httpd_req_t *request)
{
    const page_t *page = request->user_ctx;
    httpd_resp_set_type(request, "text/plain; charset=utf-8");
    page->write(send_line, request);
    return httpd_resp_sendstr_chunk(request, NULL);
}

static esp_err_t start_server(const page_t *pages)
{
    httpd_handle_t server;
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    esp_err_t error = httpd_start(&server, &config);
    for (; error == ESP_OK && pages->path != NULL; pages++) {
        const httpd_uri_t uri = {.uri = pages->path,
                                 .method = HTTP_GET,
                                 .handler = on_get,
                                 .user_ctx = (void *)pages};
        error = httpd_register_uri_handler(server, &uri);
    }
    return error;
}

esp_err_t network_save(const char *name, const char *password)
{
    wifi_config_t config;
    if (strlen(name) >= sizeof(config.sta.ssid) || strlen(password) >= sizeof(config.sta.password)) {
        return ESP_ERR_INVALID_SIZE;
    }
    nvs_handle_t storage;
    esp_err_t error = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage);
    if (error != ESP_OK) {
        return error;
    }
    error = nvs_set_str(storage, "name", name);
    if (error == ESP_OK) {
        error = nvs_set_str(storage, "password", password);
    }
    if (error == ESP_OK) {
        error = nvs_commit(storage);
    }
    nvs_close(storage);
    return error;
}

static bool load(wifi_config_t *config)
{
    nvs_handle_t storage;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &storage) != ESP_OK) {
        return false;
    }
    size_t name_size = sizeof(config->sta.ssid), password_size = sizeof(config->sta.password);
    bool found =
        nvs_get_str(storage, "name", (char *)config->sta.ssid, &name_size) == ESP_OK &&
        nvs_get_str(storage, "password", (char *)config->sta.password, &password_size) == ESP_OK;
    nvs_close(storage);
    return found;
}

void network_print_state(void)
{
    esp_netif_ip_info_t address;
    if (station != NULL && esp_netif_get_ip_info(station, &address) == ESP_OK &&
        address.ip.addr != 0) {
        printf("wifi : http://" HOST_NAME ".local ou http://" IPSTR "\n", IP2STR(&address.ip));
    } else {
        printf("wifi : %s\n", station ? "pas encore connecté" : "aucun réseau enregistré");
    }
}

static esp_err_t initialize(void)
{
    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if (initialized) {
        return ESP_OK;
    }
    esp_err_t error = esp_netif_init();
    if (error == ESP_OK) error = esp_event_loop_create_default();
    if (error != ESP_OK) return error;
    esp_netif_create_default_wifi_ap();
    error = esp_wifi_init(&init);
    if (error == ESP_OK) error = esp_wifi_set_storage(WIFI_STORAGE_RAM);
    if (error == ESP_OK)
        error = esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    initialized = error == ESP_OK;
    return error;
}

bool network_share(char *params, size_t size)
{
    char password[17];
    snprintf(password, sizeof(password), "%08lx%08lx", (unsigned long)esp_random(),
             (unsigned long)esp_random());
    wifi_config_t config = {
        .ap = {.ssid = GUEST_NETWORK, .channel = 1, .authmode = WIFI_AUTH_WPA2_PSK,
               .max_connection = 1}};
    memcpy(config.ap.password, password, strlen(password));
    has_guest = false;
    esp_err_t error = initialize();
    // Avec le WiFi de la maison, le réseau temporaire partage son canal.
    if (error == ESP_OK) error = esp_wifi_set_mode(station ? WIFI_MODE_APSTA : WIFI_MODE_AP);
    if (error == ESP_OK) error = esp_wifi_set_config(WIFI_IF_AP, &config);
    if (error == ESP_OK) error = esp_wifi_start();
    snprintf(params, size,
             "{\"config\":{\"ap\":{\"enable\":false},\"sta\":{\"ssid\":\"" GUEST_NETWORK
             "\",\"pass\":\"%s\",\"enable\":true}}}",
             password);
    memset(password, 0, sizeof(password));
    memset(&config, 0, sizeof(config));
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "Réseau temporaire : %s", esp_err_to_name(error));
    }
    return error == ESP_OK;
}

bool network_wait_guest(int timeout_ms)
{
    for (int waited = 0; waited < timeout_ms && !has_guest; waited += 100) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    return has_guest;
}

void network_unshare(void)
{
    if (!initialized) {
        return;
    }
    if (station) {
        esp_wifi_set_mode(WIFI_MODE_STA);
    } else {
        esp_wifi_stop();
    }
    has_guest = false;
}

static esp_err_t start(wifi_config_t *config, const page_t *pages)
{
    esp_sntp_config_t time = ESP_NETIF_SNTP_DEFAULT_CONFIG(TIME_SERVER);
    time.sync_cb = on_time;
    esp_err_t error = initialize();
    if (error != ESP_OK) return error;
    station = esp_netif_create_default_wifi_sta();
    esp_netif_set_hostname(station, HOST_NAME);
    error = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL);
    if (error == ESP_OK) error = esp_wifi_set_mode(WIFI_MODE_STA);
    if (error == ESP_OK) error = esp_wifi_set_config(WIFI_IF_STA, config);
    if (error == ESP_OK) error = mdns_init();
    if (error == ESP_OK) error = mdns_hostname_set(HOST_NAME);
    if (error == ESP_OK) error = start_server(pages);
    if (error == ESP_OK) error = esp_netif_sntp_init(&time);
    if (error == ESP_OK) error = esp_wifi_start();
    if (error == ESP_OK) error = esp_wifi_connect();
    const esp_timer_create_args_t retry = {.callback = reconnect, .name = "wifi"};
    esp_timer_handle_t timer;
    if (error == ESP_OK) error = esp_timer_create(&retry, &timer);
    if (error == ESP_OK) error = esp_timer_start_periodic(timer, RETRY_US);
    return error;
}

void network_start(const page_t *pages, int wait_ms)
{
    wifi_config_t config = {0};
    if (!load(&config)) {
        return;
    }
    esp_err_t error = start(&config, pages);
    memset(&config, 0, sizeof(config));
    if (error != ESP_OK) {
        // L'essai compte plus que son suivi : on continue sans réseau.
        ESP_LOGE(TAG, "WiFi indisponible : %s", esp_err_to_name(error));
        return;
    }
    for (int waited = 0; waited < wait_ms && !has_time; waited += 100) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
