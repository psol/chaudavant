// SPDX-License-Identifier: MPL-2.0
#include "saved_state_store.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "nvs.h"
#include "saved_state.h"

#define NAMESPACE "state"
#define KEY "json"

static const char TAG[] = "saved_state";

static esp_err_t read_text(char **text, size_t *size)
{
    nvs_handle_t nvs;
    esp_err_t error = nvs_open(NAMESPACE, NVS_READONLY, &nvs);
    if (error != ESP_OK) {
        return error;
    }
    error = nvs_get_blob(nvs, KEY, NULL, size);
    if (error == ESP_OK) {
        *text = malloc(*size);
        error = *text ? nvs_get_blob(nvs, KEY, *text, size) : ESP_ERR_NO_MEM;
    }
    nvs_close(nvs);
    return error;
}

saved_state_result_t saved_state_load(app_saved_t *saved)
{
    memset(saved, 0, sizeof(*saved));
    char *text = NULL;
    size_t size = 0;
    esp_err_t error = read_text(&text, &size);
    bool read = error == ESP_OK && saved_state_read(text, size, saved);
    free(text);
    if (error == ESP_ERR_NVS_NOT_FOUND) {
        return SAVED_STATE_NONE;
    }
    if (!read) {
        ESP_LOGE(TAG, "État illisible : %s, %u octets", esp_err_to_name(error), (unsigned)size);
    }
    return read ? SAVED_STATE_READ : SAVED_STATE_UNREADABLE;
}

bool saved_state_save(const app_saved_t *saved)
{
    char *text = saved_state_write(saved);
    if (!text) {
        ESP_LOGE(TAG, "Plus de mémoire pour enregistrer l'état");
        return false;
    }
    nvs_handle_t nvs;
    esp_err_t error = nvs_open(NAMESPACE, NVS_READWRITE, &nvs);
    if (error == ESP_OK) {
        error = nvs_set_blob(nvs, KEY, text, strlen(text));
        if (error == ESP_OK) {
            error = nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    free(text);
    if (error != ESP_OK) {
        ESP_LOGE(TAG, "État non enregistré : %s", esp_err_to_name(error));
    }
    return error == ESP_OK;
}
