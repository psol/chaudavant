// SPDX-License-Identifier: MPL-2.0
#include "plug_store.h"

#include "nvs.h"

#define NAMESPACE "plug"
#define KEY "address"

bool plug_store_load(plug_address_t *address)
{
    nvs_handle_t nvs;
    if (nvs_open(NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return false;
    }
    size_t size = sizeof(*address);
    esp_err_t error = nvs_get_blob(nvs, KEY, address, &size);
    nvs_close(nvs);
    return error == ESP_OK && size == sizeof(*address);
}

bool plug_store_save(const plug_address_t *address)
{
    nvs_handle_t nvs;
    if (nvs_open(NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) {
        return false;
    }
    esp_err_t error = nvs_set_blob(nvs, KEY, address, sizeof(*address));
    if (error == ESP_OK) {
        error = nvs_commit(nvs);
    }
    nvs_close(nvs);
    return error == ESP_OK;
}
