// SPDX-License-Identifier: MPL-2.0
#include "setup_network.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "setup_network";

#define NETWORK_NAME "chaudavant-essai"
#define NETWORK_CHANNEL 1
#define HTTP_TIMEOUT_MS 10000
#define PLUG_HAS_ADDRESS BIT0

static struct {
    bool initialized;
    bool started;
    EventGroupHandle_t events;
    char password[17];
    esp_ip4_addr_t plug;
} network;

static void on_address_assigned(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    const ip_event_assigned_ip_to_client_t *event = data;
    network.plug = event->ip;
    ESP_LOGI(TAG, "Adresse donnée à la prise : " IPSTR, IP2STR(&event->ip));
    xEventGroupSetBits(network.events, PLUG_HAS_ADDRESS);
}

static esp_err_t initialize(void)
{
    network.events = xEventGroupCreate();
    ESP_RETURN_ON_FALSE(network.events, ESP_ERR_NO_MEM, TAG, "événements");
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "netif");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "boucle d'événements");
    esp_netif_create_default_wifi_ap();
    const wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&config), TAG, "WiFi");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "stockage");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_ASSIGNED_IP_TO_CLIENT,
                                                   on_address_assigned, NULL),
                        TAG, "adresse");
    network.initialized = true;
    return ESP_OK;
}

esp_err_t setup_network_start(void)
{
    if (network.started) {
        return ESP_OK;
    }
    if (!network.initialized) {
        ESP_RETURN_ON_ERROR(initialize(), TAG, "initialisation");
    }
    // Un nouveau mot de passe à chaque ouverture, connu seulement de la carte et de la prise.
    snprintf(network.password, sizeof(network.password), "%08lx%08lx",
             (unsigned long)esp_random(), (unsigned long)esp_random());
    wifi_config_t config = {
        .ap = {.ssid = NETWORK_NAME,
               .channel = NETWORK_CHANNEL,
               .authmode = WIFI_AUTH_WPA2_PSK,
               .max_connection = 1},
    };
    memcpy(config.ap.password, network.password, strlen(network.password));
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_AP), TAG, "mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &config), TAG, "configuration");
    xEventGroupClearBits(network.events, PLUG_HAS_ADDRESS);
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "démarrage");
    network.started = true;
    return ESP_OK;
}

void setup_network_stop(void)
{
    if (network.started) {
        esp_wifi_stop();
        network.started = false;
    }
}

void setup_network_join_params(char *params, size_t size)
{
    snprintf(params, size,
             "{\"config\":{\"sta\":{\"ssid\":\"" NETWORK_NAME
             "\",\"pass\":\"%s\",\"enable\":true}}}",
             network.password);
}

bool setup_network_wait_plug(uint32_t timeout_ms)
{
    if (!network.started) {
        return false;
    }
    return xEventGroupWaitBits(network.events, PLUG_HAS_ADDRESS, pdFALSE, pdTRUE,
                               pdMS_TO_TICKS(timeout_ms)) & PLUG_HAS_ADDRESS;
}

esp_err_t setup_network_call(const char *method, const char *params, char *response, size_t size)
{
    response[0] = '\0';
    if (!setup_network_wait_plug(0)) {
        return ESP_ERR_INVALID_STATE;
    }
    static char body[1024];
    int length = snprintf(body, sizeof(body), "{\"id\":1,\"method\":\"%s\"%s%s}", method,
                          params ? ",\"params\":" : "", params ? params : "");
    if (length < 0 || length >= (int)sizeof(body)) {
        return ESP_ERR_INVALID_SIZE;
    }
    char url[48];
    snprintf(url, sizeof(url), "http://" IPSTR "/rpc", IP2STR(&network.plug));
    const esp_http_client_config_t config = {.url = url,
                                             .method = HTTP_METHOD_POST,
                                             .timeout_ms = HTTP_TIMEOUT_MS,
                                             .disable_auto_redirect = true};
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_err_t error = esp_http_client_open(client, length);
    if (error == ESP_OK && esp_http_client_write(client, body, length) != length) {
        error = ESP_FAIL;
    }
    if (error == ESP_OK && esp_http_client_fetch_headers(client) < 0) {
        error = ESP_FAIL;
    }
    if (error == ESP_OK) {
        int read = esp_http_client_read_response(client, response, size - 1);
        response[read > 0 ? read : 0] = '\0';
        int status = esp_http_client_get_status_code(client);
        // Une redirection voudrait dire que la prise exige HTTPS (« enhanced_security »).
        if (status != 200) {
            ESP_LOGW(TAG, "Statut HTTP %d", status);
            error = ESP_ERR_INVALID_RESPONSE;
        }
    }
    esp_http_client_cleanup(client);
    return error;
}
