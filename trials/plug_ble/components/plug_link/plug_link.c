// SPDX-License-Identifier: MPL-2.0
#include "plug_link.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"

// Fournie par NimBLE, sans en-tête public.
void ble_store_config_init(void);

static const char *TAG = "plug_link";

// Réglages.
#define SYNC_TIMEOUT_MS 5000
#define CONNECT_TIMEOUT_MS 15000
#define OPERATION_TIMEOUT_MS 10000
#define SECURITY_TIMEOUT_MS 35000  // Le protocole d'appairage abandonne seul après 30 s.
#define SECURITY_POLL_MS 100
#define RESPONSE_POLL_MS 100
#define RESPONSE_POLL_COUNT 100
#define EMPTY_READ_MAX 20
#define ATT_HEADER_SIZE 3
#define SHELLY_COMPANY_ID 0x0BA9
#define SHELLY_BLOCK_FLAGS 0x01

// Codes d'erreur ATT qui signifient « connexion à chiffrer ou à appairer d'abord ».
#define IS_SECURITY_ERROR(status)                              \
    ((status) == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHEN) || \
     (status) == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_AUTHOR) || \
     (status) == BLE_HS_ATT_ERR(BLE_ATT_ERR_INSUFFICIENT_ENC))

// UUID publiés par Shelly, octet de poids faible en premier.
// Service 5f6d4f53-5f52-5043-5f53-56435f49445f
static const ble_uuid128_t SERVICE_UUID =
    BLE_UUID128_INIT(0x5f, 0x44, 0x49, 0x5f, 0x43, 0x56, 0x53, 0x5f,
                     0x43, 0x50, 0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Données 5f6d4f53-5f52-5043-5f64-6174615f5f5f
static const ble_uuid128_t DATA_UUID =
    BLE_UUID128_INIT(0x5f, 0x5f, 0x5f, 0x61, 0x74, 0x61, 0x64, 0x5f,
                     0x43, 0x50, 0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Longueur envoyée 5f6d4f53-5f52-5043-5f74-785f63746c5f
static const ble_uuid128_t TX_LENGTH_UUID =
    BLE_UUID128_INIT(0x5f, 0x6c, 0x74, 0x63, 0x5f, 0x78, 0x74, 0x5f,
                     0x43, 0x50, 0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);
// Longueur reçue 5f6d4f53-5f52-5043-5f72-785f63746c5f
static const ble_uuid128_t RX_LENGTH_UUID =
    BLE_UUID128_INIT(0x5f, 0x6c, 0x74, 0x63, 0x5f, 0x78, 0x72, 0x5f,
                     0x43, 0x50, 0x52, 0x5f, 0x53, 0x4f, 0x6d, 0x5f);

// Une seule opération à la fois. Son numéro écarte la réponse tardive d'une opération
// déjà abandonnée.
static struct {
    SemaphoreHandle_t done;
    portMUX_TYPE lock;
    uint32_t id;
    bool pending;
    bool security;  // L'opération attend la fin du chiffrement.
    int status;
} operation = {.lock = portMUX_INITIALIZER_UNLOCKED};

static struct {
    SemaphoreHandle_t synced;
    uint16_t connection;
    uint8_t own_address_type;
    plug_advert_cb_t on_advert;
    uint16_t service_start, service_end;
    int service_count;
    uint16_t data, tx_length, rx_length;
    uint8_t chunk[BLE_ATT_ATTR_MAX_LEN];
    uint16_t chunk_size;
    uint32_t next_request;
    plug_failure_t failure;
} plug_link = {.connection = BLE_HS_CONN_HANDLE_NONE};

static void *operation_begin(void)
{
    xSemaphoreTake(operation.done, 0);
    taskENTER_CRITICAL(&operation.lock);
    uint32_t id = ++operation.id;
    operation.pending = true;
    operation.security = false;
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

// started est le code rendu par NimBLE au lancement de l'opération.
static int operation_wait(void *id, int started, uint32_t timeout_ms)
{
    if (started != 0) {
        operation_end(id, started);
    }
    if (xSemaphoreTake(operation.done, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        operation_end(id, BLE_HS_ETIMEOUT);
        xSemaphoreTake(operation.done, 0);
        return BLE_HS_ETIMEOUT;
    }
    return operation.status;
}

// Garde la première erreur d'une session : les suivantes en découlent souvent.
static int keep_failure(char step, int status)
{
    if (status != 0 && plug_link.failure.status == 0) {
        plug_link.failure.step = step;
        plug_link.failure.status = status;
    }
    return status;
}

plug_failure_t plug_link_failure(void)
{
    return plug_link.failure;
}

static esp_err_t to_esp_error(int status)
{
    if (status == 0) {
        return ESP_OK;
    }
    if (IS_SECURITY_ERROR(status)) {
        return ESP_ERR_NOT_ALLOWED;
    }
    return status == BLE_HS_ETIMEOUT ? ESP_ERR_TIMEOUT : ESP_FAIL;
}

// Annonces -------------------------------------------------------------------------------

// Les données de Shelly sont une suite de blocs : un octet de type, puis une valeur dont la
// longueur dépend du type. Les indicateurs viennent en premier.
static void read_advert(const struct ble_gap_disc_desc *found)
{
    struct ble_hs_adv_fields fields;
    if (plug_link.on_advert == NULL ||
        ble_hs_adv_parse_fields(&fields, found->data, found->length_data) != 0) {
        return;
    }
    plug_advert_t advert = {.rssi = found->rssi, .address.type = found->addr.type};
    memcpy(advert.address.value, found->addr.val, sizeof(advert.address.value));

    bool is_shelly = false;
    const uint8_t *data = fields.mfg_data;
    if (data != NULL && fields.mfg_data_len >= 2 &&
        (data[0] | data[1] << 8) == SHELLY_COMPANY_ID) {
        is_shelly = true;
        if (fields.mfg_data_len >= 5 && data[2] == SHELLY_BLOCK_FLAGS) {
            advert.has_flags = true;
            advert.flags = data[3] | data[4] << 8;
        }
    }
    if (fields.name != NULL) {
        size_t length = fields.name_len < sizeof(advert.name) - 1 ? fields.name_len
                                                                 : sizeof(advert.name) - 1;
        memcpy(advert.name, fields.name, length);
        is_shelly = is_shelly || strncasecmp(advert.name, "shelly", 6) == 0;
    }
    if (is_shelly) {
        plug_link.on_advert(&advert);
    }
}

// Événements -----------------------------------------------------------------------------

static int on_gap_event(struct ble_gap_event *event, void *id)
{
    switch (event->type) {
    case BLE_GAP_EVENT_DISC:
        read_advert(&event->disc);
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
        ESP_LOGI(TAG, "Déconnexion, raison %d", event->disconnect.reason);
        plug_link.connection = BLE_HS_CONN_HANDLE_NONE;
        plug_link.failure.disconnect_reason = event->disconnect.reason;
        // L'opération en cours, quelle qu'elle soit, ne se terminera plus.
        operation_end((void *)(uintptr_t)operation.id, BLE_HS_ENOTCONN);
        break;
    case BLE_GAP_EVENT_ENC_CHANGE:
        // L'événement porte l'identifiant de la connexion, pas celui de l'opération. La prise peut aussi
        // demander le chiffrement d'elle-même : il ne termine que l'opération qui l'attend.
        if (operation.security) {
            operation_end((void *)(uintptr_t)operation.id, event->enc_change.status);
        }
        break;
    case BLE_GAP_EVENT_REPEAT_PAIRING: {
        struct ble_gap_conn_desc description;
        if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &description) == 0) {
            ble_store_util_delete_peer(&description.peer_id_addr);
        }
        return BLE_GAP_REPEAT_PAIRING_RETRY;
    }
    default:
        break;
    }
    return 0;
}

static int on_mtu(uint16_t connection, const struct ble_gatt_error *error, uint16_t mtu,
                  void *id)
{
    if (error->status == 0) {
        ESP_LOGI(TAG, "MTU : %u", mtu);
    }
    operation_end(id, error->status);
    return 0;
}

static int on_service(uint16_t connection, const struct ble_gatt_error *error,
                      const struct ble_gatt_svc *service, void *id)
{
    if (error->status == 0) {
        if (operation_is_current(id)) {
            plug_link.service_start = service->start_handle;
            plug_link.service_end = service->end_handle;
        }
        return 0;
    }
    operation_end(id, error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}

static int on_any_service(uint16_t connection, const struct ble_gatt_error *error,
                          const struct ble_gatt_svc *service, void *id)
{
    if (error->status == 0) {
        char uuid[BLE_UUID_STR_LEN];
        ESP_LOGI(TAG, "Service présent : %s", ble_uuid_to_str(&service->uuid.u, uuid));
        plug_link.service_count++;
        return 0;
    }
    operation_end(id, error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}

// Preuve de l'absence du service de pilotage : les autres services répondent-ils, et la liaison est-elle
// chiffrée ? Codé 0x1NN si elle l'est, NN étant le nombre de services.
static void note_missing_service(void)
{
    plug_link.service_count = 0;
    void *id = operation_begin();
    int status = operation_wait(
        id, ble_gattc_disc_all_svcs(plug_link.connection, on_any_service, id), OPERATION_TIMEOUT_MS);
    struct ble_gap_conn_desc current;
    bool encrypted = ble_gap_conn_find(plug_link.connection, &current) == 0 &&
                     current.sec_state.encrypted;
    ESP_LOGW(TAG, "Pilotage absent, %d services, chiffré : %d, code %d", plug_link.service_count,
             encrypted, status);
    keep_failure('d', status);
    keep_failure('a', plug_link.service_count | (encrypted ? 0x100 : 0));
}

static int on_characteristic(uint16_t connection, const struct ble_gatt_error *error,
                             const struct ble_gatt_chr *characteristic, void *id)
{
    if (error->status == 0) {
        const ble_uuid_t *uuid = &characteristic->uuid.u;
        if (!operation_is_current(id)) {
            return 0;
        }
        if (ble_uuid_cmp(uuid, &DATA_UUID.u) == 0) {
            plug_link.data = characteristic->val_handle;
        } else if (ble_uuid_cmp(uuid, &TX_LENGTH_UUID.u) == 0) {
            plug_link.tx_length = characteristic->val_handle;
        } else if (ble_uuid_cmp(uuid, &RX_LENGTH_UUID.u) == 0) {
            plug_link.rx_length = characteristic->val_handle;
        }
        return 0;
    }
    operation_end(id, error->status == BLE_HS_EDONE ? 0 : error->status);
    return 0;
}

static int on_write(uint16_t connection, const struct ble_gatt_error *error,
                    struct ble_gatt_attr *attribute, void *id)
{
    operation_end(id, error->status);
    return 0;
}

static int on_read(uint16_t connection, const struct ble_gatt_error *error,
                   struct ble_gatt_attr *attribute, void *id)
{
    int status = error->status;
    if (status == 0 && operation_is_current(id)) {
        status = ble_hs_mbuf_to_flat(attribute->om, plug_link.chunk, sizeof(plug_link.chunk),
                                     &plug_link.chunk_size);
    }
    operation_end(id, status);
    return 0;
}

// Opérations -----------------------------------------------------------------------------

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

static esp_err_t discover(void)
{
    plug_link.service_start = plug_link.service_end = 0;
    plug_link.data = plug_link.tx_length = plug_link.rx_length = 0;

    void *id = operation_begin();
    int status = operation_wait(
        id,
        ble_gattc_disc_svc_by_uuid(plug_link.connection, &SERVICE_UUID.u, on_service, id),
        OPERATION_TIMEOUT_MS);
    if (keep_failure('d', status) != 0) {
        return to_esp_error(status);
    }
    if (plug_link.service_start == 0) {
        note_missing_service();
        return ESP_ERR_NOT_FOUND;
    }
    id = operation_begin();
    status = operation_wait(id,
                            ble_gattc_disc_all_chrs(plug_link.connection,
                                                    plug_link.service_start,
                                                    plug_link.service_end, on_characteristic, id),
                            OPERATION_TIMEOUT_MS);
    if (keep_failure('d', status) != 0) {
        return to_esp_error(status);
    }
    bool complete = plug_link.data != 0 && plug_link.tx_length != 0 && plug_link.rx_length != 0;
    return complete ? ESP_OK : ESP_ERR_NOT_FOUND;
}

// La prise négocie souvent la MTU elle-même dès la connexion : NimBLE répond alors
// BLE_HS_EALREADY, ce qui n'est pas une erreur.
static void exchange_mtu(void)
{
    void *id = operation_begin();
    int started = ble_gattc_exchange_mtu(plug_link.connection, on_mtu, id);
    int status = operation_wait(id, started, OPERATION_TIMEOUT_MS);
    if (status != 0 && status != BLE_HS_EALREADY) {
        // Sans gravité : les échanges se font alors par morceaux de 20 octets.
        ESP_LOGW(TAG, "MTU non négociée, code NimBLE %d", status);
    }
}

esp_err_t plug_link_scan(uint32_t duration_ms, plug_advert_cb_t on_advert)
{
    const struct ble_gap_disc_params params = {.passive = 0, .filter_duplicates = 0};
    plug_link.on_advert = on_advert;
    void *id = operation_begin();
    int started =
        ble_gap_disc(plug_link.own_address_type, duration_ms, &params, on_gap_event, id);
    int status = operation_wait(id, started, duration_ms + OPERATION_TIMEOUT_MS);
    plug_link.on_advert = NULL;
    return to_esp_error(status);
}

esp_err_t plug_link_secure(bool fresh)
{
    if (!plug_link_is_connected()) {
        return ESP_ERR_INVALID_STATE;
    }
    struct ble_gap_conn_desc current;
    if (!fresh && ble_gap_conn_find(plug_link.connection, &current) == 0 &&
        current.sec_state.encrypted) {
        ESP_LOGI(TAG, "Déjà chiffré, à la demande de la prise");
        return ESP_OK;
    }
    void *id = operation_begin();
    operation.security = true;
    int started = fresh ? ble_gap_pair_initiate(plug_link.connection)
                        : ble_gap_security_initiate(plug_link.connection);
    // La prise demande parfois le chiffrement la première, et NimBLE l'a déjà lancé : on attend sa fin.
    if (started == BLE_HS_EALREADY) {
        started = 0;
    }
    // Quand la prise demande le chiffrement au même moment, sa fin peut nous échapper : on relit aussi
    // l'état de la connexion.
    for (int waited = 0; started == 0 && !fresh && waited < SECURITY_TIMEOUT_MS && operation.pending;
         waited += SECURITY_POLL_MS) {
        if (ble_gap_conn_find(plug_link.connection, &current) == 0 && current.sec_state.encrypted) {
            operation_end(id, 0);
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(SECURITY_POLL_MS));
    }
    int status = operation_wait(id, started, SECURITY_POLL_MS + (fresh ? SECURITY_TIMEOUT_MS : 0));
    if (keep_failure('s', status) != 0) {
        ESP_LOGW(TAG, "Chiffrement refusé, code NimBLE %d (0x%x)", status, status);
        return status == BLE_HS_ETIMEOUT ? ESP_ERR_TIMEOUT : ESP_ERR_NOT_ALLOWED;
    }
    struct ble_gap_conn_desc description;
    if (ble_gap_conn_find(plug_link.connection, &description) == 0) {
        ESP_LOGI(TAG, "Chiffré : %d, appairage conservé : %d, clé de %d octets",
                 description.sec_state.encrypted, description.sec_state.bonded,
                 description.sec_state.key_size);
    }
    return ESP_OK;
}

esp_err_t plug_link_connect(const plug_address_t *address, plug_link_mode_t mode)
{
    plug_link_disconnect();
    memset(&plug_link.failure, 0, sizeof(plug_link.failure));

    uint8_t own_type = plug_link.own_address_type;
    if (mode == PLUG_LINK_STRANGER) {
        ble_addr_t stranger;
        int status = ble_hs_id_gen_rnd(0, &stranger);
        if (status == 0) {
            status = ble_hs_id_set_rnd(stranger.val);
        }
        if (status != 0) {
            return ESP_FAIL;
        }
        own_type = BLE_OWN_ADDR_RANDOM;
    }

    ble_addr_t peer = {.type = address->type};
    memcpy(peer.val, address->value, sizeof(peer.val));
    void *id = operation_begin();
    int started = ble_gap_connect(own_type, &peer, CONNECT_TIMEOUT_MS, NULL, on_gap_event, id);
    int status = operation_wait(id, started, CONNECT_TIMEOUT_MS + OPERATION_TIMEOUT_MS);
    if (keep_failure('c', status) != 0) {
        ble_gap_conn_cancel();
        ESP_LOGW(TAG, "Connexion impossible, code NimBLE %d", status);
        return to_esp_error(status);
    }

    esp_err_t error = ESP_OK;
    if (mode == PLUG_LINK_PAIRED) {
        error = plug_link_secure(false);
    }
    if (error == ESP_OK) {
        error = discover();
    }
    if (error == ESP_OK) {
        exchange_mtu();
    }
    // Pour un service absent, la connexion reste ouverte : la prise a bien répondu.
    if (error != ESP_OK && error != ESP_ERR_NOT_FOUND) {
        plug_link_disconnect();
    }
    return error;
}

void plug_link_disconnect(void)
{
    if (!plug_link_is_connected()) {
        return;
    }
    void *id = operation_begin();
    int started = ble_gap_terminate(plug_link.connection, BLE_ERR_REM_USER_CONN_TERM);
    // L'événement de déconnexion remet la connexion à zéro. S'il manque, on l'oublie quand même.
    if (operation_wait(id, started, OPERATION_TIMEOUT_MS) == BLE_HS_ETIMEOUT) {
        ESP_LOGW(TAG, "Déconnexion sans réponse");
    }
    plug_link.connection = BLE_HS_CONN_HANDLE_NONE;
}

bool plug_link_is_connected(void)
{
    return plug_link.connection != BLE_HS_CONN_HANDLE_NONE;
}

static int send_request(const char *request, size_t size)
{
    const uint8_t length[4] = {size >> 24, size >> 16, size >> 8, size};
    int status = write_value(plug_link.tx_length, length, sizeof(length));
    size_t chunk = ble_att_mtu(plug_link.connection) - ATT_HEADER_SIZE;
    for (size_t sent = 0; status == 0 && sent < size; sent += chunk) {
        size_t part = size - sent < chunk ? size - sent : chunk;
        status = write_value(plug_link.data, request + sent, part);
    }
    return status;
}

static esp_err_t receive_response(char *response, size_t size)
{
    uint32_t expected = 0;
    for (int attempt = 0; expected == 0 && attempt < RESPONSE_POLL_COUNT; attempt++) {
        int status = keep_failure('r', read_value(plug_link.rx_length));
        if (status != 0) {
            return to_esp_error(status);
        }
        if (plug_link.chunk_size < 4) {
            return ESP_ERR_INVALID_RESPONSE;
        }
        const uint8_t *length = plug_link.chunk;
        expected = (uint32_t)length[0] << 24 | length[1] << 16 | length[2] << 8 | length[3];
        if (expected == 0) {
            vTaskDelay(pdMS_TO_TICKS(RESPONSE_POLL_MS));
        }
    }
    if (expected == 0) {
        return ESP_ERR_TIMEOUT;
    }
    if (expected >= size) {
        ESP_LOGW(TAG, "Réponse trop longue : %" PRIu32 " octets", expected);
        return ESP_ERR_INVALID_SIZE;
    }

    size_t received = 0;
    for (int empty = 0; received < expected && empty < EMPTY_READ_MAX;) {
        int status = keep_failure('r', read_value(plug_link.data));
        if (status != 0) {
            return to_esp_error(status);
        }
        if (plug_link.chunk_size == 0) {
            empty++;
            vTaskDelay(pdMS_TO_TICKS(RESPONSE_POLL_MS));
            continue;
        }
        size_t room = expected - received;
        size_t part = plug_link.chunk_size < room ? plug_link.chunk_size : room;
        memcpy(response + received, plug_link.chunk, part);
        received += part;
    }
    response[received] = '\0';
    return received == expected ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t plug_link_call(const char *method, const char *params, char *response, size_t size)
{
    response[0] = '\0';
    if (!plug_link_is_connected() || plug_link.data == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    static char request[1024];
    uint32_t number = ++plug_link.next_request;
    int length = snprintf(request, sizeof(request),
                          "{\"id\":%" PRIu32 ",\"src\":\"chaudavant\",\"method\":\"%s\"%s%s}",
                          number, method, params ? ",\"params\":" : "", params ? params : "");
    if (length < 0 || length >= (int)sizeof(request)) {
        return ESP_ERR_INVALID_SIZE;
    }
    int status = send_request(request, length);
    if (keep_failure('e', status) != 0) {
        ESP_LOGW(TAG, "Requête refusée, code NimBLE %d (0x%x)", status, status);
        return to_esp_error(status);
    }
    esp_err_t error = receive_response(response, size);
    if (error != ESP_OK) {
        return error;
    }
    char expected[24];
    snprintf(expected, sizeof(expected), "\"id\":%" PRIu32, number);
    return strstr(response, expected) != NULL ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t plug_link_forget(void)
{
    plug_link_disconnect();
    return ble_store_clear() == 0 ? ESP_OK : ESP_FAIL;
}

int plug_link_bond_count(void)
{
    int count = 0;
    return ble_store_util_count(BLE_STORE_OBJ_TYPE_PEER_SEC, &count) == 0 ? count : -1;
}

// Démarrage ------------------------------------------------------------------------------

static void on_sync(void)
{
    if (ble_hs_util_ensure_addr(0) == 0 &&
        ble_hs_id_infer_auto(0, &plug_link.own_address_type) == 0) {
        xSemaphoreGive(plug_link.synced);
    }
}

static void on_reset(int reason)
{
    ESP_LOGE(TAG, "Bluetooth réinitialisé, raison %d", reason);
}

static void host_task(void *argument)
{
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t plug_link_init(void)
{
    operation.done = xSemaphoreCreateBinary();
    plug_link.synced = xSemaphoreCreateBinary();
    ESP_RETURN_ON_FALSE(operation.done && plug_link.synced, ESP_ERR_NO_MEM, TAG, "sémaphores");
    ESP_RETURN_ON_ERROR(nimble_port_init(), TAG, "NimBLE");

    ble_hs_cfg.sync_cb = on_sync;
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    // « Just Works » : c'est le seul appairage que propose la prise.
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
    ble_store_config_init();
    nimble_port_freertos_init(host_task);

    bool ready = xSemaphoreTake(plug_link.synced, pdMS_TO_TICKS(SYNC_TIMEOUT_MS)) == pdTRUE;
    return ready ? ESP_OK : ESP_ERR_TIMEOUT;
}
