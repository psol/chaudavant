// SPDX-License-Identifier: MPL-2.0
#include "plug_http.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"

static const char *TAG = "plug_http";

#define HTTP_TIMEOUT_MS 10000

static bool registered;
static volatile bool has_address;
static esp_ip4_addr_t plug;

static void on_address_assigned(void *argument, esp_event_base_t base, int32_t id, void *data)
{
    const ip_event_assigned_ip_to_client_t *event = data;
    plug = event->ip;
    has_address = true;
}

esp_err_t plug_http_init(void)
{
    has_address = false;
    if (registered) {
        return ESP_OK;
    }
    esp_err_t error = esp_event_handler_register(IP_EVENT, IP_EVENT_ASSIGNED_IP_TO_CLIENT,
                                                 on_address_assigned, NULL);
    registered = error == ESP_OK;
    return error;
}

esp_err_t plug_http_call(const char *method, const char *params, char *response, size_t size)
{
    response[0] = '\0';
    if (!has_address) {
        return ESP_ERR_INVALID_STATE;
    }
    static char body[1024];
    int length = snprintf(body, sizeof(body), "{\"id\":1,\"method\":\"%s\"%s%s}", method,
                          params ? ",\"params\":" : "", params ? params : "");
    if (length < 0 || length >= (int)sizeof(body)) {
        return ESP_ERR_INVALID_SIZE;
    }
    char url[48];
    snprintf(url, sizeof(url), "http://" IPSTR "/rpc", IP2STR(&plug));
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
