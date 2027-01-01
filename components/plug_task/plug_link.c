// SPDX-License-Identifier: MPL-2.0
#include "plug_link.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

static const char *TAG = "plug_link";

// Réglages.
#define START_TIMEOUT_MS 5000
#define SEARCH_MS 6000
#define CONNECT_TIMEOUT_MS 10000 // Une connexion prend normalement 0,6 s.
#define OPERATION_TIMEOUT_MS 5000
#define CANCEL_TIMEOUT_MS 1000   // En plus du délai de NimBLE, qui renonce normalement le premier.
#define RESPONSE_POLL_MS 100
#define RESPONSE_POLL_COUNT 50
#define EMPTY_READ_MAX 20
#define REQUEST_SIZE 512
#define ATT_HEADER_SIZE 3
#define SHELLY_COMPANY_ID 0x0BA9

// UUID publiés par Shelly, octet de poids faible en premier.
// Service 5f6d4f53-5f52-5043-5f53-56435f49445f
static const ble_uuid128_t SERVICE_UUID = BLE_UUID128_INIT(0x5f, 0x44, 0x49, 0x5f, 0x43, 0x56, 0x53, 0x5f, 0x43, 0x50,
                                                           0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Données 5f6d4f53-5f52-5043-5f64-6174615f5f5f
static const ble_uuid128_t DATA_UUID = BLE_UUID128_INIT(0x5f, 0x5f, 0x5f, 0x61, 0x74, 0x61, 0x64, 0x5f, 0x43, 0x50, 0x52,
                                                        0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Longueur envoyée 5f6d4f53-5f52-5043-5f74-785f63746c5f
static const ble_uuid128_t TX_LENGTH_UUID = BLE_UUID128_INIT(0x5f, 0x6c, 0x74, 0x63, 0x5f, 0x78, 0x74, 0x5f, 0x43, 0x50,
                                                             0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Longueur reçue 5f6d4f53-5f52-5043-5f72-785f63746c5f
static const ble_uuid128_t RX_LENGTH_UUID = BLE_UUID128_INIT(0x5f, 0x6c, 0x74, 0x63, 0x5f, 0x78, 0x72, 0x5f, 0x43, 0x50,
                                                             0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);

// Une seule opération à la fois. NimBLE annonce sa fin depuis sa propre tâche. Le numéro écarte la fin tardive d'une
// opération déjà abandonnée.
static struct {
    SemaphoreHandle_t done;
    portMUX_TYPE lock;
    uint32_t id;
    bool pending;
    int status;
} operation = {.lock = portMUX_INITIALIZER_UNLOCKED};

static struct {
    SemaphoreHandle_t started;
    uint8_t own_address_type;
    volatile uint16_t connection;
    uint16_t service_start, service_end;
    uint16_t data, tx_length, rx_length; // Les caractéristiques du service.
    uint8_t chunk[BLE_ATT_ATTR_MAX_LEN]; // La dernière valeur lue.
    uint16_t chunk_size;
    uint32_t last_request;
    found_plug_t *found; // Pendant une recherche.
    int found_count;
} plug_link = {.connection = BLE_HS_CONN_HANDLE_NONE};

static void *operation_begin(void)
{
    xSemaphoreTake(operation.done, 0);
    taskENTER_CRITICAL(&operation.lock);
    uint32_t id = ++operation.id;
    operation.pending = true;
    taskEXIT_CRITICAL(&operation.lock);
    return (void *)(uintptr_t)id;
}

static bool operation_is_current(void *id)
{
    taskENTER_CRITICAL(&operation.lock);
    bool current = operation.pending && operation.id == (uint32_t)(uintptr_t)id;
    taskEXIT_CRITICAL(&operation.lock);
    return current;
}

static void operation_end(void *id, int status)
{
    taskENTER_CRITICAL(&operation.lock);
    bool current = operation.pending && operation.id == (uint32_t)(uintptr_t)id;
    if (current) {
        operation.pending = false;
        operation.status = status;
    }
    taskEXIT_CRITICAL(&operation.lock);
    if (current) {
        xSemaphoreGive(operation.done);
    }
}

// `started` est le code rendu par NimBLE au lancement de l'opération.
static int operation_wait(void *id, int started, uint32_t timeout_ms)
{
    if (started != 0) {
        operation_end(id, started);
    }
    if (xSemaphoreTake(operation.done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        operation_end(id, BLE_HS_ETIMEOUT);
        xSemaphoreTake(operation.done, 0);
    }
    return operation.status;
}

static bool is_connected(void)
{
    return plug_link.connection != BLE_HS_CONN_HANDLE_NONE;
}

// Événements, dans la tâche de NimBLE --------------------------------------------------------------------

static void note_advert(const struct ble_gap_disc_desc *seen)
{
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, seen->data, seen->length_data) != 0) {
        return;
    }
    const uint8_t *maker = fields.mfg_data;
    bool is_shelly = maker && fields.mfg_data_len >= 2 && (maker[0] | maker[1] << 8) == SHELLY_COMPANY_ID;
    found_plug_t *found = NULL;
    for (int i = 0; i < plug_link.found_count; i++) {
        if (memcmp(plug_link.found[i].address.value, seen->addr.val, sizeof(seen->addr.val)) == 0) {
            found = &plug_link.found[i];
        }
    }
    if (!found && is_shelly && plug_link.found_count < PLUG_FOUND_MAX) {
        found = &plug_link.found[plug_link.found_count++];
        *found = (found_plug_t){.address.type = seen->addr.type, .name = "Shelly"};
        memcpy(found->address.value, seen->addr.val, sizeof(seen->addr.val));
    }
    if (!found) {
        return;
    }
    found->rssi = seen->rssi;
    if (fields.name) { // Il arrive souvent dans une seconde annonce.
        size_t length = fields.name_len < PLUG_NAME_SIZE - 1 ? fields.name_len : PLUG_NAME_SIZE - 1;
        memcpy(found->name, fields.name, length);
        found->name[length] = '\0';
    }
}

static int on_gap_event(struct ble_gap_event *event, void *id)
{
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        if (operation_is_current(id)) {
            note_advert(&event->disc);
        }
        break;
    case BLE_GAP_EVENT_DISC_COMPLETE:
        operation_end(id, 0);
        break;
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            if (!operation_is_current(id)) {
                // L'appelant a déjà renoncé.
                ble_gap_terminate(event->connect.conn_handle, BLE_ERR_REM_USER_CONN_TERM);
                break;
            }
            plug_link.connection = event->connect.conn_handle;
        }
        operation_end(id, event->connect.status);
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        if (event->disconnect.conn.conn_handle != plug_link.connection) {
            break; // Une connexion déjà oubliée.
        }
        plug_link.connection = BLE_HS_CONN_HANDLE_NONE;
        // L'opération en cours, quelle qu'elle soit, ne se terminera plus.
        operation_end((void *)(uintptr_t)operation.id, BLE_HS_ENOTCONN);
        break;
    default:
        break;
    }
    return 0;
}

static int on_mtu(uint16_t connection, const struct ble_gatt_error *error, uint16_t mtu, void *id)
{
    operation_end(id, error->status);
    return 0;
}

static int on_service(uint16_t connection, const struct ble_gatt_error *error, const struct ble_gatt_svc *service,
                      void *id)
{
    if (error->status != 0) {
        operation_end(id, error->status == BLE_HS_EDONE ? 0 : error->status);
    } else if (operation_is_current(id)) {
        plug_link.service_start = service->start_handle;
        plug_link.service_end = service->end_handle;
    }
    return 0;
}

static int on_characteristic(uint16_t connection, const struct ble_gatt_error *error,
                             const struct ble_gatt_chr *characteristic, void *id)
{
    if (error->status != 0) {
        operation_end(id, error->status == BLE_HS_EDONE ? 0 : error->status);
        return 0;
    }
    if (!operation_is_current(id)) {
        return 0;
    }
    const ble_uuid_t *uuid = &characteristic->uuid.u;
    if (ble_uuid_cmp(uuid, &DATA_UUID.u) == 0) {
        plug_link.data = characteristic->val_handle;
    } else if (ble_uuid_cmp(uuid, &TX_LENGTH_UUID.u) == 0) {
        plug_link.tx_length = characteristic->val_handle;
    } else if (ble_uuid_cmp(uuid, &RX_LENGTH_UUID.u) == 0) {
        plug_link.rx_length = characteristic->val_handle;
    }
    return 0;
}

static int on_write(uint16_t connection, const struct ble_gatt_error *error, struct ble_gatt_attr *attribute, void *id)
{
    operation_end(id, error->status);
    return 0;
}

static int on_read(uint16_t connection, const struct ble_gatt_error *error, struct ble_gatt_attr *attribute, void *id)
{
    int status = error->status;
    if (status == 0 && operation_is_current(id)) {
        status = ble_hs_mbuf_to_flat(attribute->om, plug_link.chunk, sizeof(plug_link.chunk), &plug_link.chunk_size);
    }
    operation_end(id, status);
    return 0;
}

// Opérations ---------------------------------------------------------------------------------------------

static int write_value(uint16_t handle, const void *data, uint16_t size)
{
    void *id = operation_begin();
    int started = ble_gattc_write_flat(plug_link.connection, handle, data, size, on_write, id);
    return operation_wait(id, started, OPERATION_TIMEOUT_MS);
}

// Le résultat est dans plug_link.chunk.
static int read_value(uint16_t handle)
{
    void *id = operation_begin();
    int started = ble_gattc_read(plug_link.connection, handle, on_read, id);
    return operation_wait(id, started, OPERATION_TIMEOUT_MS);
}

static bool find_service(void)
{
    plug_link.service_start = plug_link.service_end = 0;
    plug_link.data = plug_link.tx_length = plug_link.rx_length = 0;
    void *id = operation_begin();
    int started = ble_gattc_disc_svc_by_uuid(plug_link.connection, &SERVICE_UUID.u, on_service, id);
    if (operation_wait(id, started, OPERATION_TIMEOUT_MS) != 0 || !plug_link.service_start) {
        return false;
    }
    id = operation_begin();
    started = ble_gattc_disc_all_chrs(plug_link.connection, plug_link.service_start, plug_link.service_end,
                                      on_characteristic, id);
    return operation_wait(id, started, OPERATION_TIMEOUT_MS) == 0 && plug_link.data && plug_link.tx_length &&
           plug_link.rx_length;
}

// La prise négocie souvent la MTU elle-même dès la connexion : NimBLE répond alors BLE_HS_EALREADY. Un échec est sans
// gravité : les échanges se font par morceaux plus petits.
static void exchange_mtu(void)
{
    void *id = operation_begin();
    int started = ble_gattc_exchange_mtu(plug_link.connection, on_mtu, id);
    operation_wait(id, started, OPERATION_TIMEOUT_MS);
}

bool plug_link_connect(const plug_address_t *address)
{
    plug_link_disconnect();
    ble_addr_t peer = {.type = address->type};
    memcpy(peer.val, address->value, sizeof(peer.val));
    void *id = operation_begin();
    int started = ble_gap_connect(plug_link.own_address_type, &peer, CONNECT_TIMEOUT_MS, NULL, on_gap_event, id);
    int status = operation_wait(id, started, CONNECT_TIMEOUT_MS + CANCEL_TIMEOUT_MS);
    if (status != 0) {
        ble_gap_conn_cancel();
        ESP_LOGW(TAG, "Connexion impossible, code NimBLE %d", status);
        return false;
    }
    if (!find_service()) {
        ESP_LOGW(TAG, "Service de pilotage introuvable");
        plug_link_disconnect();
        return false;
    }
    exchange_mtu();
    return is_connected();
}

void plug_link_disconnect(void)
{
    if (!is_connected()) {
        return;
    }
    void *id = operation_begin();
    int started = ble_gap_terminate(plug_link.connection, BLE_ERR_REM_USER_CONN_TERM);
    operation_wait(id, started, OPERATION_TIMEOUT_MS);
    // L'événement de déconnexion l'a déjà fait. S'il manque, on l'oublie quand même.
    plug_link.connection = BLE_HS_CONN_HANDLE_NONE;
}

static int by_signal(const void *a, const void *b)
{
    return ((const found_plug_t *)b)->rssi - ((const found_plug_t *)a)->rssi;
}

int plug_link_search(found_plug_t found[PLUG_FOUND_MAX])
{
    plug_link_disconnect();
    const struct ble_gap_disc_params params = {.passive = 0, .filter_duplicates = 0};
    plug_link.found = found;
    plug_link.found_count = 0;
    void *id = operation_begin();
    int started = ble_gap_disc(plug_link.own_address_type, SEARCH_MS, &params, on_gap_event, id);
    int status = operation_wait(id, started, SEARCH_MS + CANCEL_TIMEOUT_MS);
    if (status != 0) {
        ble_gap_disc_cancel();
        ESP_LOGW(TAG, "Recherche interrompue, code NimBLE %d", status);
    }
    qsort(found, plug_link.found_count, sizeof(found[0]), by_signal);
    return plug_link.found_count;
}

// Messages -----------------------------------------------------------------------------------------------

static bool send_request(const char *request, size_t size)
{
    const uint8_t length[4] = {size >> 24, size >> 16, size >> 8, size};
    int status = write_value(plug_link.tx_length, length, sizeof(length));
    uint16_t mtu = ble_att_mtu(plug_link.connection);
    size_t chunk = (mtu ? mtu : BLE_ATT_MTU_DFLT) - ATT_HEADER_SIZE; // 0 si la liaison vient de couper.
    for (size_t sent = 0; status == 0 && sent < size; sent += chunk) {
        size_t part = size - sent < chunk ? size - sent : chunk;
        status = write_value(plug_link.data, request + sent, part);
    }
    if (status != 0) {
        ESP_LOGW(TAG, "Requête non envoyée, code NimBLE %d", status);
    }
    return status == 0;
}

// La longueur de la réponse, 0 si elle n'arrive pas.
static uint32_t wait_for_response(void)
{
    for (int i = 0; i < RESPONSE_POLL_COUNT; i++) {
        if (read_value(plug_link.rx_length) != 0 || plug_link.chunk_size < 4) {
            return 0;
        }
        const uint8_t *bytes = plug_link.chunk;
        uint32_t length = (uint32_t)bytes[0] << 24 | bytes[1] << 16 | bytes[2] << 8 | bytes[3];
        if (length) {
            return length;
        }
        vTaskDelay(pdMS_TO_TICKS(RESPONSE_POLL_MS));
    }
    return 0;
}

static bool receive_response(char *response, size_t size)
{
    uint32_t expected = wait_for_response();
    if (!expected || expected >= size) {
        ESP_LOGW(TAG, "Réponse de %" PRIu32 " octets, pour %u au plus", expected, (unsigned)size - 1);
        return false;
    }
    size_t received = 0;
    for (int empty = 0; received < expected && empty < EMPTY_READ_MAX;) {
        if (read_value(plug_link.data) != 0) {
            return false;
        }
        if (plug_link.chunk_size == 0) {
            empty++;
            vTaskDelay(pdMS_TO_TICKS(RESPONSE_POLL_MS));
            continue;
        }
        size_t room = expected - received, part = plug_link.chunk_size < room ? plug_link.chunk_size : room;
        memcpy(response + received, plug_link.chunk, part);
        received += part;
    }
    response[received] = '\0';
    return received == expected;
}

bool plug_link_call(const char *method, const char *params, char *response, size_t size)
{
    static char request[REQUEST_SIZE];
    uint32_t number = ++plug_link.last_request;
    int length = snprintf(request, sizeof(request),
                          "{\"id\":%" PRIu32 ",\"src\":\"chaudavant\",\"method\":\"%s\"%s%s}", number, method,
                          params ? ",\"params\":" : "", params ? params : "");
    if (!is_connected() || length >= (int)sizeof(request) || !send_request(request, length) ||
        !receive_response(response, size)) {
        return false;
    }
    ESP_LOGD(TAG, "%s\n%s", request, response);
    // La réponse à un autre message voudrait dire que les deux bouts ne se suivent plus : mieux vaut se reconnecter.
    char expected[24];
    snprintf(expected, sizeof(expected), "\"id\":%" PRIu32 ",", number);
    return strstr(response, expected) != NULL;
}

// Démarrage ----------------------------------------------------------------------------------------------

static void on_sync(void)
{
    if (ble_hs_util_ensure_addr(0) == 0 && ble_hs_id_infer_auto(0, &plug_link.own_address_type) == 0) {
        xSemaphoreGive(plug_link.started);
    }
}

static void on_reset(int reason)
{
    ESP_LOGE(TAG, "Bluetooth réinitialisé, raison %d", reason);
}

static void run_host(void *context)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

bool plug_link_init(void)
{
    operation.done = xSemaphoreCreateBinary();
    plug_link.started = xSemaphoreCreateBinary();
    if (!operation.done || !plug_link.started || nimble_port_init() != ESP_OK) {
        return false;
    }
    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    nimble_port_freertos_init(run_host);
    return xSemaphoreTake(plug_link.started, pdMS_TO_TICKS(START_TIMEOUT_MS)) == pdTRUE;
}
