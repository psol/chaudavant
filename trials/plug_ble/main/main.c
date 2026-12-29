// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #5, piloté par la console série. Les commandes sont décrites
// par « help », le déroulé de l'essai dans README.md.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_console.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "plug_link.h"
#include "setup_network.h"

// Réglages.
#define SCAN_MS 10000
#define ON_TIME_MS 2000
#define JOIN_TIMEOUT_MS 60000
#define PAIRING_WINDOW_PARAMS "{\"timeout\":180}"
#define NVS_NAMESPACE "plug_ble"
#define NVS_KEY "address"

static char response[6144];
static plug_address_t target;
static bool has_target;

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

static void load_target(void)
{
    nvs_handle_t storage;
    size_t size = sizeof(target);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &storage) == ESP_OK) {
        has_target = nvs_get_blob(storage, NVS_KEY, &target, &size) == ESP_OK;
        nvs_close(storage);
    }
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
        printf("Aucune prise choisie : lancer « scan ».\n");
        return ESP_ERR_INVALID_STATE;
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

// Commandes ------------------------------------------------------------------------------

static plug_advert_t best;

static void on_advert(const plug_advert_t *advert)
{
    bool known = memcmp(&best.address, &advert->address, sizeof(best.address)) == 0;
    if (best.rssi != 0 && !known && advert->rssi <= best.rssi) {
        return;
    }
    plug_advert_t previous = best;
    best = *advert;
    // Le nom et les indicateurs arrivent parfois dans deux annonces séparées.
    if (known && best.name[0] == '\0') {
        memcpy(best.name, previous.name, sizeof(best.name));
    }
    if (known && !best.has_flags) {
        best.has_flags = previous.has_flags;
        best.flags = previous.flags;
    }
}

// Retient l'appareil Shelly le plus proche.
static int cmd_scan(int argc, char **argv)
{
    memset(&best, 0, sizeof(best));
    plug_link_disconnect();
    esp_err_t error = plug_link_scan(SCAN_MS, on_advert);
    if (error == ESP_OK && best.rssi == 0) {
        error = ESP_ERR_NOT_FOUND;
    }
    if (error == ESP_OK) {
        target = best.address;
        has_target = true;
        save_target();
        printf("%s ", best.name[0] ? best.name : "(sans nom)");
        print_address(&target);
        printf(" %d dBm", best.rssi);
        if (best.has_flags) {
            printf(", indicateurs 0x%04x, %s", best.flags,
                   best.flags & PLUG_FLAG_LOCKED ? "VERROUILLÉE" : "non verrouillée");
        }
        printf("\n");
    }
    return report("scan", error);
}

static int cmd_connect(int argc, char **argv)
{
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
    plug_link_disconnect();
    return report("disconnect", ESP_OK);
}

static int cmd_rpc(int argc, char **argv)
{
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
    if (argc < 2) {
        return 1;
    }
    esp_err_t error =
        setup_network_call(argv[1], json_argument(argc, argv), response, sizeof(response));
    printf("%s\n", response);
    return report(argv[1], error);
}

// Ouvre l'appairage par la connexion en cours, puis s'appaire.
static int cmd_pair(int argc, char **argv)
{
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
    return report("forget", plug_link_forget());
}

// Fait rejoindre à la prise le WiFi temporaire de la carte.
static int cmd_join(int argc, char **argv)
{
    if (report("WiFi temporaire", setup_network_start())) {
        return 1;
    }
    char params[160];
    setup_network_join_params(params, sizeof(params));
    esp_err_t error = call("WiFi.SetConfig", params);
    memset(params, 0, sizeof(params));
    if (report("WiFi.SetConfig", error)) {
        return 1;
    }
    return report("prise sur le réseau",
                  setup_network_wait_plug(JOIN_TIMEOUT_MS) ? ESP_OK : ESP_ERR_TIMEOUT);
}

// Coupe toutes les connexions WiFi de la prise par le Bluetooth, puis celui de la carte.
static int cmd_leave(int argc, char **argv)
{
    int failed = report("WiFi.SetConfig",
                        call("WiFi.SetConfig", "{\"config\":{\"ap\":{\"enable\":false},"
                                               "\"sta\":{\"enable\":false},"
                                               "\"sta1\":{\"enable\":false}}}"));
    if (!failed) {
        setup_network_stop();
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
static esp_err_t run_session(plug_link_mode_t mode, int64_t *uptime)
{
    *uptime = -1;
    esp_err_t error = open_link(mode);
    if (error == ESP_OK) {
        error = call("Sys.GetStatus", NULL);
    }
    if (error == ESP_OK) {
        const char *field = strstr(response, "\"uptime\":");
        *uptime = field ? atoll(field + strlen("\"uptime\":")) : -1;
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
        esp_err_t error = run_session(paired ? PLUG_LINK_PAIRED : PLUG_LINK_OPEN, &uptime);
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

static int cmd_memory(int argc, char **argv)
{
    printf("Mémoire libre : %" PRIu32 " octets, minimum atteint : %" PRIu32 "\n",
           esp_get_free_heap_size(), esp_get_minimum_free_heap_size());
    return 0;
}

// Démarrage ------------------------------------------------------------------------------

static const esp_console_cmd_t COMMANDS[] = {
    {.command = "scan", .help = "Cherche la prise la plus proche et la retient", .func = cmd_scan},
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
    {.command = "memory", .help = "Affiche la mémoire libre", .func = cmd_memory},
};

void app_main(void)
{
    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    ESP_ERROR_CHECK(error);
    load_target();
    ESP_ERROR_CHECK(plug_link_init());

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
}
