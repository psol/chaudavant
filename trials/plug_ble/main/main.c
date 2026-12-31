// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire des tickets #5 et #25, piloté par la console série. Les commandes sont
// décrites par « help », le déroulé de l'essai dans README.md.
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_console.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "plug_http.h"
#include "plug_link.h"

// Réglages.
#define SCAN_MS 10000
#define ON_TIME_MS 2000
#define JOIN_TIMEOUT_MS 60000
#define PAIRING_WINDOW_PARAMS "{\"timeout\":180}"
#define TIME_WAIT_MS 20000
#define LOCAL_TIME "CET-1CEST,M3.5.0,M10.5.0/3"
#define WATCH_MINUTES_DEFAULT 5
#define WATCH_NAMESPACE "watch2"  // À changer avec record_t, pour ne pas relire un ancien format.
#define RECORD_BLOCK 32
#define RECORD_MAX 320  // Plus de 24 heures, à une session toutes les 5 minutes.
#define NVS_NAMESPACE "plug_ble"
#define NVS_KEY "trial_address"
#define FOUND_MAX 8

// Adresses retenues par les essais du ticket #5 : la prise en 1.8.99, à ne plus toucher.
static const struct {
    const char *space;
    const char *key;
} PROTECTED_KEYS[] = {{"plug_ble", "address"}};
#define PROTECTED_MAX (sizeof(PROTECTED_KEYS) / sizeof(PROTECTED_KEYS[0]))

static char response[6144];
static plug_address_t target;
static bool has_target;
static plug_address_t protected_plugs[PROTECTED_MAX];
static size_t protected_count;
static atomic_bool watching, stopping;

// Outils ---------------------------------------------------------------------------------

static void print_address(const plug_address_t *address)
{
    for (int i = 5; i >= 0; i--) {
        printf("%02x%s", address->value[i], i ? ":" : "");
    }
}

static int report(const char *step, esp_err_t error)
{
    printf("[%" PRId64 " s] %s : %s\n", esp_timer_get_time() / 1000000, step,
           error == ESP_OK ? "OK" : esp_err_to_name(error));
    return error == ESP_OK ? 0 : 1;
}

static void save_target(void)
{
    nvs_handle_t storage;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage) == ESP_OK) {
        nvs_set_blob(storage, NVS_KEY, &target, sizeof(target));
        nvs_commit(storage);
        nvs_close(storage);
    }
}

static bool load_address(const char *space, const char *key, plug_address_t *address)
{
    nvs_handle_t storage;
    size_t size = sizeof(*address);
    if (nvs_open(space, NVS_READONLY, &storage) != ESP_OK) {
        return false;
    }
    bool found = nvs_get_blob(storage, key, address, &size) == ESP_OK && size == sizeof(*address);
    nvs_close(storage);
    return found;
}

static bool same_address(const plug_address_t *a, const plug_address_t *b)
{
    return memcmp(a->value, b->value, sizeof(a->value)) == 0;
}

static bool is_protected(const plug_address_t *address)
{
    for (size_t i = 0; i < protected_count; i++) {
        if (same_address(address, &protected_plugs[i])) {
            return true;
        }
    }
    return false;
}

static void load_addresses(void)
{
    for (size_t i = 0; i < PROTECTED_MAX; i++) {
        if (load_address(PROTECTED_KEYS[i].space, PROTECTED_KEYS[i].key,
                         &protected_plugs[protected_count])) {
            printf("Prise protégée : ");
            print_address(&protected_plugs[protected_count++]);
            printf("\n");
        }
    }
    if (protected_count == 0) {
        printf("ATTENTION : aucune prise protégée, vérifier l'adresse avant « target ».\n");
    }
    has_target = load_address(NVS_NAMESPACE, NVS_KEY, &target);
}

// Un échec de la requête elle-même, ou une réponse d'erreur de la prise.
static esp_err_t call(const char *method, const char *params)
{
    esp_err_t error = plug_link_call(method, params, response, sizeof(response));
    if (error == ESP_OK && strstr(response, "\"error\":{") != NULL) {
        printf("%s\n", response);
        return ESP_FAIL;
    }
    return error;
}

static esp_err_t open_link(plug_link_mode_t mode)
{
    if (!has_target) {
        printf("Aucune prise choisie : lancer « scan », puis « target ».\n");
        return ESP_ERR_INVALID_STATE;
    }
    if (is_protected(&target)) {
        printf("Prise protégée, connexion refusée.\n");
        return ESP_ERR_NOT_ALLOWED;
    }
    return plug_link_connect(&target, mode);
}

// La console retire les guillemets : on écrit le JSON avec des apostrophes.
static char *json_argument(int argc, char **argv)
{
    static char params[512];
    if (argc < 3) {
        return NULL;
    }
    params[0] = '\0';
    for (int i = 2; i < argc; i++) {
        strlcat(params, i > 2 ? " " : "", sizeof(params));
        strlcat(params, argv[i], sizeof(params));
    }
    for (char *c = params; *c; c++) {
        if (*c == '\'') {
            *c = '"';
        }
    }
    return params;
}

// Pendant « watch », la liaison sert à la tâche de fond.
static bool refuse_if_watching(void)
{
    if (watching) {
        printf("« watch » est en cours : « stop » l'arrête.\n");
    }
    return watching;
}

// Commandes ------------------------------------------------------------------------------

static plug_advert_t found[FOUND_MAX];
static size_t found_count;

static void on_advert(const plug_advert_t *advert)
{
    size_t i = 0;
    while (i < found_count && !same_address(&found[i].address, &advert->address)) {
        i++;
    }
    if (i == FOUND_MAX) {
        return;
    }
    if (i == found_count) {
        found[found_count++] = *advert;
        return;
    }
    // Le nom et les indicateurs arrivent parfois dans deux annonces séparées.
    found[i].rssi = advert->rssi;
    if (advert->name[0] != '\0') {
        memcpy(found[i].name, advert->name, sizeof(found[i].name));
    }
    if (advert->has_flags) {
        found[i].has_flags = true;
        found[i].flags = advert->flags;
    }
}

// Liste les appareils Shelly, sans en choisir ni s'y connecter.
static int cmd_scan(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    found_count = 0;
    plug_link_disconnect();
    esp_err_t error = plug_link_scan(SCAN_MS, on_advert);
    if (error == ESP_OK && found_count == 0) {
        error = ESP_ERR_NOT_FOUND;
    }
    for (size_t i = 0; i < found_count; i++) {
        const plug_advert_t *plug = &found[i];
        printf("%s ", plug->name[0] ? plug->name : "(sans nom)");
        print_address(&plug->address);
        printf(" %d dBm", plug->rssi);
        if (plug->has_flags) {
            printf(", indicateurs 0x%04x, %s", plug->flags,
                   plug->flags & PLUG_FLAG_LOCKED ? "VERROUILLÉE" : "non verrouillée");
        }
        if (is_protected(&plug->address)) {
            printf(", PROTÉGÉE");
        } else if (has_target && same_address(&plug->address, &target)) {
            printf(", choisie");
        }
        printf("\n");
    }
    return report("scan", error);
}

// Choisit la prise d'essai parmi celles du dernier « scan », par son adresse complète.
static int cmd_target(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    unsigned int byte[6];
    plug_address_t wanted = {0};
    if (argc != 2 || sscanf(argv[1], "%2x:%2x:%2x:%2x:%2x:%2x", &byte[5], &byte[4], &byte[3],
                            &byte[2], &byte[1], &byte[0]) != 6) {
        printf("target aa:bb:cc:dd:ee:ff\n");
        return 1;
    }
    for (int i = 0; i < 6; i++) {
        wanted.value[i] = byte[i];
    }
    if (is_protected(&wanted)) {
        printf("Prise protégée.\n");
        return report("target", ESP_ERR_NOT_ALLOWED);
    }
    for (size_t i = 0; i < found_count; i++) {
        if (same_address(&found[i].address, &wanted)) {
            plug_link_disconnect();
            target = found[i].address;
            has_target = true;
            save_target();
            return report("target", ESP_OK);
        }
    }
    return report("target", ESP_ERR_NOT_FOUND);
}

static int cmd_connect(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    plug_link_mode_t mode = PLUG_LINK_PAIRED;
    if (argc > 1 && strcmp(argv[1], "open") == 0) {
        mode = PLUG_LINK_OPEN;
    } else if (argc > 1 && strcmp(argv[1], "stranger") == 0) {
        mode = PLUG_LINK_STRANGER;
    }
    return report("connect", open_link(mode));
}

static int cmd_disconnect(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    plug_link_disconnect();
    return report("disconnect", ESP_OK);
}

static int cmd_rpc(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    if (argc < 2) {
        return 1;
    }
    esp_err_t error =
        plug_link_call(argv[1], json_argument(argc, argv), response, sizeof(response));
    printf("%s\n", response);
    return report(argv[1], error);
}

static int cmd_http(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    if (argc < 2) {
        return 1;
    }
    esp_err_t error =
        plug_http_call(argv[1], json_argument(argc, argv), response, sizeof(response));
    printf("%s\n", response);
    return report(argv[1], error);
}

// Ouvre l'appairage par la connexion en cours, puis s'appaire.
static int cmd_pair(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    esp_err_t error = plug_link_is_connected() ? ESP_OK : open_link(PLUG_LINK_OPEN);
    if (report("connexion", error)) {
        return 1;
    }
    report("BLE.SetConfig", call("BLE.SetConfig", "{\"config\":{\"rpc\":{\"enable\":true}}}"));
    report("BLE.StartPairing", call("BLE.StartPairing", PAIRING_WINDOW_PARAMS));
    int failed = report("appairage", plug_link_secure(false));
    printf("Appairages enregistrés dans la carte : %d\n", plug_link_bond_count());
    return failed;
}

static int cmd_forget(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    return report("forget", plug_link_forget());
}

// Fait rejoindre à la prise le WiFi temporaire de la carte.
static int cmd_join(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    char params[192];
    bool shared = network_share(params, sizeof(params));
    esp_err_t error = shared ? plug_http_init() : ESP_FAIL;
    if (report("WiFi temporaire", error)) {
        return 1;
    }
    error = call("WiFi.SetConfig", params);
    memset(params, 0, sizeof(params));
    if (report("WiFi.SetConfig", error)) {
        return 1;
    }
    return report("prise sur le réseau",
                  network_wait_guest(JOIN_TIMEOUT_MS) ? ESP_OK : ESP_ERR_TIMEOUT);
}

// Coupe toutes les connexions WiFi de la prise par le Bluetooth, puis celui de la carte.
static int cmd_leave(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    int failed = report("WiFi.SetConfig",
                        call("WiFi.SetConfig", "{\"config\":{\"ap\":{\"enable\":false},"
                                               "\"sta\":{\"enable\":false},"
                                               "\"sta1\":{\"enable\":false}}}"));
    if (!failed) {
        network_unshare();
        failed = report("WiFi.GetConfig", call("WiFi.GetConfig", NULL));
        printf("%s\n", response);
    }
    return failed;
}

static esp_err_t set_and_check(bool on)
{
    esp_err_t error = call("Switch.Set", on ? "{\"id\":0,\"on\":true}" : "{\"id\":0,\"on\":false}");
    if (error == ESP_OK) {
        error = call("Switch.GetStatus", "{\"id\":0}");
    }
    if (error == ESP_OK &&
        strstr(response, on ? "\"output\":true" : "\"output\":false") == NULL) {
        printf("%s\n", response);
        error = ESP_ERR_INVALID_RESPONSE;
    }
    return error;
}

// Une session complète, comme à un réveil du contrôleur.
static char read_provision(void);

static esp_err_t run_session(plug_link_mode_t mode, int64_t *uptime, char *provision)
{
    *uptime = -1;
    esp_err_t error = open_link(mode);
    if (error == ESP_OK) {
        error = call("Sys.GetStatus", NULL);
    }
    if (error == ESP_OK) {
        const char *field = strstr(response, "\"uptime\":");
        *uptime = field ? atoll(field + strlen("\"uptime\":")) : -1;
        *provision = read_provision();
        error = set_and_check(true);
        vTaskDelay(pdMS_TO_TICKS(ON_TIME_MS));
        // On éteint même si l'allumage a échoué.
        esp_err_t off = set_and_check(false);
        error = error == ESP_OK ? off : error;
    }
    plug_link_disconnect();
    return error;
}

// Répète des sessions, chacune avec une nouvelle connexion.
static int cmd_cycle(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    int minutes = argc > 1 ? atoi(argv[1]) : 0;
    int count = argc > 2 ? atoi(argv[2]) : 1;
    bool paired = argc > 3 && strcmp(argv[3], "paired") == 0;
    int failures = 0;
    if (minutes < 0 || count < 1) {
        return 1;
    }
    for (int i = 1; i <= count; i++) {
        int64_t uptime;
        int64_t start = esp_timer_get_time();
        char provision = '?';
        esp_err_t error =
            run_session(paired ? PLUG_LINK_PAIRED : PLUG_LINK_OPEN, &uptime, &provision);
        failures += error != ESP_OK;
        printf("[%" PRId64 " s] session %d/%d : %s, prise démarrée depuis %" PRId64
               " s, durée %" PRId64 " ms, échecs %d\n",
               start / 1000000, i, count, error == ESP_OK ? "OK" : esp_err_to_name(error), uptime,
               (esp_timer_get_time() - start) / 1000, failures);
        if (i < count) {
            vTaskDelay(pdMS_TO_TICKS(minutes * 60 * 1000));
        }
    }
    return failures ? 1 : 0;
}

// Se présente comme un client inconnu. Chaque étape doit être refusée si la prise est appairée. Seul un refus
// explicite de la prise compte : une coupure ou un délai dépassé ne prouve rien.
static int cmd_stranger(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    esp_err_t error = open_link(PLUG_LINK_STRANGER);
    report("connexion de l'inconnu", error);
    bool accepted = false;
    bool refused;
    if (error == ESP_ERR_NOT_FOUND) {
        printf("Le service de pilotage est absent.\n");
        refused = true;
    } else if (error == ESP_OK) {
        esp_err_t reading = call("Switch.GetStatus", "{\"id\":0}");
        report("lecture par l'inconnu", reading);
        // La prise coupe peut-être la connexion après un refus.
        if (!plug_link_is_connected()) {
            open_link(PLUG_LINK_STRANGER);
        }
        esp_err_t writing = call("Switch.Set", "{\"id\":0,\"on\":false}");
        report("écriture par l'inconnu", writing);
        accepted = reading == ESP_OK || writing == ESP_OK;
        refused = reading == ESP_ERR_NOT_ALLOWED && writing == ESP_ERR_NOT_ALLOWED;
    } else {
        refused = false;
    }
    if (!plug_link_is_connected()) {
        open_link(PLUG_LINK_STRANGER);
    }
    if (plug_link_is_connected()) {
        esp_err_t pairing = plug_link_secure(true);
        report("appairage de l'inconnu", pairing);
        accepted = accepted || pairing == ESP_OK;
        refused = refused && pairing == ESP_ERR_NOT_ALLOWED;
    } else {
        refused = false;
    }
    plug_link_disconnect();
    printf("Résultat : %s\n", accepted  ? "ÉCHEC, l'inconnu est accepté"
                            : refused ? "l'inconnu est refusé"
                                      : "non concluant, lire les étapes ci-dessus");
    return refused && !accepted ? 0 : 1;
}

// Suivi sans le Mac -----------------------------------------------------------------------

// Un relevé par session, gardé en flash : il survit à un redémarrage de la carte.
typedef struct {
    uint32_t time;        // Secondes Unix, ou secondes depuis le démarrage sans serveur de temps.
    uint32_t uptime;      // Depuis le démarrage de la prise, UINT32_MAX si inconnu.
    int32_t session;      // Résultat du client appairé.
    int32_t bonds;        // Appairages encore enregistrés dans la carte.
    uint16_t duration_ms;
    char provision;       // Première lettre de l'état annoncé par la prise, « ? » si inconnu.
    char step;            // Étape de l'échec, voir plug_failure_t. « - » sans erreur Bluetooth.
    uint16_t status;
    uint16_t disconnect_reason;
    char visible;         // Après un échec : « v » verrouillée, « o » ouverte, « n » non vue.
} record_t;

typedef struct {
    uint32_t active;
    uint32_t minutes;
} watch_state_t;

static record_t records[RECORD_MAX];
static atomic_int record_count;
static watch_state_t watch_state;
static nvs_handle_t watch_storage;
static TaskHandle_t watcher;

static void report_storage(esp_err_t error)
{
    if (error == ESP_OK) {
        error = nvs_commit(watch_storage);
    }
    if (error != ESP_OK) {
        report("écriture en flash", error);
    }
}

static void save_watch_state(void)
{
    report_storage(nvs_set_blob(watch_storage, "state", &watch_state, sizeof(watch_state)));
}

// Seul le dernier bloc est réécrit, pour ménager la flash.
static void save_record(const record_t *record)
{
    int count = record_count;
    if (count == RECORD_MAX) {
        return;
    }
    int first = count / RECORD_BLOCK * RECORD_BLOCK;
    char key[16];
    records[count] = *record;
    record_count = count + 1;
    snprintf(key, sizeof(key), "r%d", first / RECORD_BLOCK);
    report_storage(nvs_set_blob(watch_storage, key, &records[first],
                                (count + 1 - first) * sizeof(record_t)));
}

static void load_watch(void)
{
    ESP_ERROR_CHECK(nvs_open(WATCH_NAMESPACE, NVS_READWRITE, &watch_storage));
    size_t size = sizeof(watch_state);
    if (nvs_get_blob(watch_storage, "state", &watch_state, &size) != ESP_OK ||
        size != sizeof(watch_state)) {
        memset(&watch_state, 0, sizeof(watch_state));
        return;
    }
    for (int block = 0; block < RECORD_MAX / RECORD_BLOCK; block++) {
        char key[16];
        snprintf(key, sizeof(key), "r%d", block);
        size = RECORD_BLOCK * sizeof(record_t);
        if (nvs_get_blob(watch_storage, key, &records[block * RECORD_BLOCK], &size) != ESP_OK) {
            break;
        }
        record_count += size / sizeof(record_t);
    }
}

static char read_provision(void)
{
    const char *key = "\"provision\":\"";
    if (call("Shelly.GetDeviceInfo", NULL) != ESP_OK) {
        return '?';
    }
    const char *field = strstr(response, key);
    return field ? field[strlen(key)] : '?';
}

static char look_for_target(void)
{
    found_count = 0;
    plug_link_scan(SCAN_MS, on_advert);
    for (size_t i = 0; i < found_count; i++) {
        if (same_address(&found[i].address, &target)) {
            return found[i].has_flags && (found[i].flags & PLUG_FLAG_LOCKED) ? 'v' : 'o';
        }
    }
    return 'n';
}

static esp_err_t watch_once(void)
{
    record_t record = {.time = time(NULL), .provision = '?', .visible = '-'};
    int64_t uptime;
    int64_t start = esp_timer_get_time();
    record.session = run_session(PLUG_LINK_PAIRED, &uptime, &record.provision);
    record.uptime = uptime < 0 ? UINT32_MAX : uptime;
    plug_failure_t failure = plug_link_failure();
    record.step = failure.status ? failure.step : '-';
    record.status = failure.status;
    record.disconnect_reason = failure.disconnect_reason;
    int64_t duration = (esp_timer_get_time() - start) / 1000;
    record.duration_ms = duration < UINT16_MAX ? duration : UINT16_MAX;
    if (record.session != ESP_OK) {
        record.visible = look_for_target();
    }
    record.bonds = plug_link_bond_count();
    save_record(&record);
    report("session appairée", record.session);
    return record.session;
}

static void watch(void *argument)
{
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        while (!stopping) {
            TickType_t start = xTaskGetTickCount();
            if (watch_once() != ESP_OK) {
                // Un contrôleur réessaierait : ce second relevé dit si l'échec est passager.
                watch_once();
            }
            while (!stopping &&
                   xTaskGetTickCount() - start < pdMS_TO_TICKS(watch_state.minutes * 60 * 1000)) {
                vTaskDelay(pdMS_TO_TICKS(200));
            }
        }
        watch_state.active = 0;
        save_watch_state();
        watching = false;
        printf("« watch » est arrêté.\n");
    }
}

static int cmd_watch(int argc, char **argv)
{
    if (refuse_if_watching()) {
        return 1;
    }
    int minutes = argc > 1 ? atoi(argv[1]) : WATCH_MINUTES_DEFAULT;
    if (minutes < 1 || !has_target || plug_link_bond_count() < 1) {
        printf("Lancer d'abord « scan », « target » et « pair ».\n");
        return 1;
    }
    plug_link_disconnect();
    nvs_erase_all(watch_storage);
    record_count = 0;
    watch_state = (watch_state_t){.active = 1, .minutes = minutes};
    save_watch_state();
    stopping = false;
    watching = true;
    xTaskNotifyGive(watcher);
    return 0;
}

static int cmd_stop(int argc, char **argv)
{
    stopping = true;
    return 0;
}

static void format_time(uint32_t seconds, char *text, size_t size)
{
    time_t value = seconds;
    struct tm parts;
    localtime_r(&value, &parts);
    strftime(text, size, "%d/%m %H:%M:%S", &parts);
}

static void write_records(emit_t emit, void *context)
{
    char line[240], moment[24];
    emit(context, "heure ; prise démarrée depuis (s) ; état ; client appairé ; durée (ms) ; "
                  "étape, code et déconnexion ; visible après échec ; appairages");
    int count = record_count;
    for (int i = 0; i < count; i++) {
        const record_t *record = &records[i];
        format_time(record->time, moment, sizeof(moment));
        snprintf(line, sizeof(line), "%s ; %" PRId64 " ; %c ; %s ; %u ; %c 0x%x 0x%x ; %c ; %" PRId32, moment,
                 record->uptime == UINT32_MAX ? -1 : (int64_t)record->uptime, record->provision,
                 esp_err_to_name(record->session), record->duration_ms, record->step, record->status,
                 record->disconnect_reason, record->visible,
                 record->bonds);
        emit(context, line);
    }
}

static void write_status(emit_t emit, void *context)
{
    char line[200], moment[24];
    int count = record_count, failures = 0;
    for (int i = 0; i < count; i++) {
        failures += records[i].session != ESP_OK;
    }
    format_time(time(NULL), moment, sizeof(moment));
    snprintf(line, sizeof(line), "%s, %s, une session toutes les %" PRIu32 " min", moment,
             watching ? "essai en cours" : "essai arrêté", watch_state.minutes);
    emit(context, line);
    snprintf(line, sizeof(line), "Sessions : %d, échecs : %d", count, failures);
    emit(context, line);
    if (count > 0) {
        const record_t *last = &records[count - 1];
        format_time(last->time, moment, sizeof(moment));
        snprintf(line, sizeof(line), "Dernière : %s, %s, prise démarrée depuis %" PRId64 " min",
                 moment, esp_err_to_name(last->session),
                 last->uptime == UINT32_MAX ? -1 : (int64_t)last->uptime / 60);
        emit(context, line);
    }
    emit(context, "Détail : /records");
}

static const page_t PAGES[] = {{"/", write_status}, {"/records", write_records}, {0}};

static void print_line(void *context, const char *line)
{
    printf("%s\n", line);
}

static int cmd_records(int argc, char **argv)
{
    write_status(print_line, NULL);
    write_records(print_line, NULL);
    network_print_state();
    return 0;
}

static int cmd_memory(int argc, char **argv)
{
    printf("Mémoire libre : %" PRIu32 " octets, minimum atteint : %" PRIu32 "\n",
           esp_get_free_heap_size(), esp_get_minimum_free_heap_size());
    nvs_stats_t stats;
    if (nvs_get_stats(NULL, &stats) == ESP_OK) {
        printf("Réglages en flash : %u entrées libres sur %u\n", (unsigned)stats.available_entries,
               (unsigned)stats.total_entries);
    }
    return 0;
}

// Démarrage ------------------------------------------------------------------------------

static const esp_console_cmd_t COMMANDS[] = {
    {.command = "scan", .help = "Liste les prises, sans s'y connecter", .func = cmd_scan},
    {.command = "target", .help = "target <adresse> : choisit la prise d'essai", .func = cmd_target},
    {.command = "connect", .help = "connect [paired|open|stranger]", .func = cmd_connect},
    {.command = "disconnect", .help = "Ferme la connexion", .func = cmd_disconnect},
    {.command = "rpc", .help = "rpc Switch.Set {'id':0,'on':true}", .func = cmd_rpc},
    {.command = "pair", .help = "Ouvre l'appairage de la prise et s'appaire", .func = cmd_pair},
    {.command = "forget", .help = "Efface les appairages de la carte", .func = cmd_forget},
    {.command = "cycle", .help = "cycle <minutes> <nombre> [paired] : connexion, allumage, extinction",
     .func = cmd_cycle},
    {.command = "stranger", .help = "Vérifie qu'un client non appairé est refusé",
     .func = cmd_stranger},
    {.command = "join", .help = "La prise rejoint le WiFi temporaire de la carte",
     .func = cmd_join},
    {.command = "leave", .help = "Coupe le WiFi de la prise, puis celui de la carte",
     .func = cmd_leave},
    {.command = "http", .help = "Comme rpc, par le WiFi temporaire", .func = cmd_http},
    {.command = "watch", .help = "watch [minutes] : sessions répétées, même sans le Mac",
     .func = cmd_watch},
    {.command = "stop", .help = "Arrête « watch »", .func = cmd_stop},
    {.command = "records", .help = "Relevés de « watch » et adresse WiFi", .func = cmd_records},
    {.command = "memory", .help = "Affiche la mémoire et la flash libres", .func = cmd_memory},
};

void app_main(void)
{
    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    ESP_ERROR_CHECK(error);
    setenv("TZ", LOCAL_TIME, 1);
    tzset();
    load_addresses();
    load_watch();
    ESP_ERROR_CHECK(plug_link_init());
    xTaskCreate(watch, "watch", 8192, NULL, 5, &watcher);
    watching = watch_state.active;

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    config.prompt = "plug>";
    config.task_stack_size = 8192;
    config.max_cmdline_length = 512;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    esp_console_dev_usb_serial_jtag_config_t device =
        ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&device, &config, &repl));
#else
    esp_console_dev_uart_config_t device = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&device, &config, &repl));
#endif
    for (size_t i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&COMMANDS[i]));
    }
    printf("Prêt. Appairages enregistrés : %d\n", plug_link_bond_count());
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    // Avant une reprise, on laisse au serveur de temps le temps de répondre.
    network_start(PAGES, TIME_WAIT_MS);
    if (watching) {
        xTaskNotifyGive(watcher);
    }
}
