// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #6, piloté par la console série. Le déroulé est dans README.md.
// Un essai tourne dans sa propre tâche : la console reste disponible pour « journal » et « stop ».
#include <inttypes.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_console.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "network.h"
#include "plug_link.h"
#include "trial.h"

// Réglages.
#define SCAN_MS 10000
#define JOURNAL_LINES 500
#define LINE_SIZE 160
#define TIME_WAIT_MS 20000
#define WORKER_STACK 8192
#define LONG_HOURS_DEFAULT 24
#define CLOCK_MINIMUM 1767225600  // 2026-01-01 : en dessous, le Metro n'a pas reçu l'heure.
#define NVS_NAMESPACE "schedule"
#define RECORD_BLOCK 32
#define RECORD_MAX 640  // Environ 3 jours, avec de la marge.
#define LOCAL_TIME "CET-1CEST,M3.5.0,M10.5.0/3"

static plug_address_t target;
static bool has_target;
static atomic_bool busy, stopping;
static TaskHandle_t worker;
static const trial_t *current;  // NULL : reprise de l'essai long.
static int current_argument;

// Les dernières lignes restent en mémoire : on les relit après avoir débranché la console.
static char journal[JOURNAL_LINES][LINE_SIZE];
static int journal_count;
static SemaphoreHandle_t journal_lock;

static int64_t now_ms(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return (int64_t)now.tv_sec * 1000 + now.tv_usec / 1000;
}

static void say(const char *format, ...)
{
    static char line[512];
    time_t seconds = now_ms() / 1000;
    struct tm parts;
    localtime_r(&seconds, &parts);
    xSemaphoreTake(journal_lock, portMAX_DELAY);
    size_t used = strftime(line, sizeof(line), "[%d/%m %H:%M:%S] ", &parts);
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line + used, sizeof(line) - used, format, arguments);
    va_end(arguments);
    strlcpy(journal[journal_count++ % JOURNAL_LINES], line, LINE_SIZE);
    printf("%s\n", line);
    xSemaphoreGive(journal_lock);
}

static void wait_ms(int ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms) + 1);
}

static bool stopped(void)
{
    return stopping;
}

// Essai long en flash ---------------------------------------------------------------------

static record_t records[RECORD_MAX];
static int record_count;
static long_state_t long_state;
static nvs_handle_t storage;

static void set_now(int64_t ms)
{
    struct timeval now = {.tv_sec = ms / 1000, .tv_usec = ms % 1000 * 1000};
    settimeofday(&now, NULL);
}

static void report_storage(esp_err_t error)
{
    if (error != ESP_OK) {
        say("ÉCHEC : écriture en flash, %s", esp_err_to_name(error));
    }
}

static void save_state(const long_state_t *state)
{
    if (state->active) {
        record_count = 0;
        nvs_erase_all(storage);
    }
    long_state = *state;
    esp_err_t error = nvs_set_blob(storage, "state", state, sizeof(*state));
    report_storage(error == ESP_OK ? nvs_commit(storage) : error);
}

// Seul le dernier bloc est réécrit, pour ménager la flash.
static void save_record(const record_t *record)
{
    if (record_count == RECORD_MAX) {
        return;
    }
    records[record_count] = *record;
    int block = record_count++ / RECORD_BLOCK;
    int first = block * RECORD_BLOCK;
    char key[16];
    snprintf(key, sizeof(key), "r%d", block);
    esp_err_t error =
        nvs_set_blob(storage, key, &records[first], (record_count - first) * sizeof(record_t));
    report_storage(error == ESP_OK ? nvs_commit(storage) : error);
}

static void load_long(void)
{
    ESP_ERROR_CHECK(nvs_open(NVS_NAMESPACE, NVS_READWRITE, &storage));
    size_t size = sizeof(long_state);
    if (nvs_get_blob(storage, "state", &long_state, &size) != ESP_OK ||
        size != sizeof(long_state)) {
        memset(&long_state, 0, sizeof(long_state));
        return;
    }
    for (int block = 0; block < RECORD_MAX / RECORD_BLOCK; block++) {
        char key[16];
        snprintf(key, sizeof(key), "r%d", block);
        size = RECORD_BLOCK * sizeof(record_t);
        if (nvs_get_blob(storage, key, &records[block * RECORD_BLOCK], &size) != ESP_OK) {
            break;
        }
        record_count += size / sizeof(record_t);
    }
}

static const trial_port_t PORT = {
    .set_now = set_now, .clock_is_exact = network_has_time, .save_state = save_state, .save_record = save_record,
    .share = network_share, .wait_guest = network_wait_guest, .unshare = network_unshare,
    .now_ms = now_ms, .wait_ms = wait_ms, .stopped = stopped, .say = say};

static void work(void *argument)
{
    while (true) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (current != NULL) {
            current->run(current_argument);
        } else {
            trial_resume(&long_state);
        }
        busy = false;
    }
}

// Commandes ------------------------------------------------------------------------------

static bool refuse_if_busy(void)
{
    if (busy) {
        printf("Un essai est en cours : « stop » l'arrête.\n");
    }
    return busy;
}

static int cmd_trial(int argc, char **argv)
{
    if (refuse_if_busy()) {
        return 1;
    }
    if (!has_target || now_ms() / 1000 < CLOCK_MINIMUM) {
        printf("Lancer d'abord « scan » et « clock ».\n");
        return 1;
    }
    for (int i = 0; i < TRIAL_COUNT; i++) {
        if (strcmp(argv[0], TRIALS[i].name) == 0) {
            current = &TRIALS[i];
        }
    }
    current_argument = argc > 1 ? atoi(argv[1]) : LONG_HOURS_DEFAULT;
    if (current_argument < 1) {
        return 1;
    }
    stopping = false;
    busy = true;
    xTaskNotifyGive(worker);
    return 0;
}

static int cmd_stop(int argc, char **argv)
{
    stopping = true;
    return 0;
}

// Les résultats se lisent par la console et par le WiFi : emit reçoit chaque ligne.
static void print_line(void *context, const char *line)
{
    printf("%s\n", line);
}

static void write_status(emit_t emit, void *context)
{
    char line[LINE_SIZE];
    snprintf(line, sizeof(line), "Essai en cours : %s",
             !busy ? "aucun" : current ? current->name : "long, repris");
    emit(context, line);
    if (journal_count > 0) {
        xSemaphoreTake(journal_lock, portMAX_DELAY);
        strlcpy(line, journal[(journal_count - 1) % JOURNAL_LINES], sizeof(line));
        xSemaphoreGive(journal_lock);
        emit(context, line);
    }
}

static void write_journal(emit_t emit, void *context)
{
    char line[LINE_SIZE];
    int first = journal_count > JOURNAL_LINES ? journal_count - JOURNAL_LINES : 0;
    int last = journal_count;
    for (int i = first; i < last; i++) {
        xSemaphoreTake(journal_lock, portMAX_DELAY);
        strlcpy(line, journal[i % JOURNAL_LINES], sizeof(line));
        xSemaphoreGive(journal_lock);
        emit(context, line);
    }
}

static size_t put_time(char *line, size_t size, int64_t ms)
{
    time_t seconds = ms / 1000;
    struct tm parts;
    localtime_r(&seconds, &parts);
    return strftime(line, size, "%d/%m %H:%M:%S ", &parts);
}

static void write_records(emit_t emit, void *context)
{
    char line[LINE_SIZE];
    if (long_state.start_ms == 0) {
        emit(context, "Aucun essai long enregistré");
        return;
    }
    size_t used = put_time(line, sizeof(line), long_state.start_ms);
    snprintf(line + used, sizeof(line) - used, "départ, écart %+" PRId64 " ms",
             long_state.first_gap_ms);
    emit(context, line);
    int states = 0, failed = 0, missed = 0, restarts = 0;
    int count = record_count;
    for (int i = 0; i < count; i++) {
        const record_t *entry = &records[i];
        used = put_time(line, sizeof(line), entry->time * 1000LL);
        char *rest = line + used;
        size_t room = sizeof(line) - used;
        switch (entry->kind) {
        case RECORD_STATE:
            states++;
            failed += entry->on != entry->wanted;
            snprintf(rest, room, "%s, prévu %s : %s%s", entry->on ? "allumée" : "éteinte",
                     entry->wanted ? "allumée" : "éteinte",
                     entry->on == entry->wanted ? "OK" : "ÉCHEC",
                     entry->gap_ms == INT32_MIN ? ", heure inconnue" : "");
            break;
        case RECORD_UNREACHABLE:
            missed++;
            snprintf(rest, room, "prise injoignable");
            break;
        case RECORD_GAP:
        case RECORD_EXACT_GAP:
            snprintf(rest, room, "écart %+" PRId32 " ms%s", entry->gap_ms,
                     entry->kind == RECORD_EXACT_GAP ? ", heure exacte" : "");
            break;
        default:
            restarts++;
            snprintf(rest, room, "redémarrage du Metro");
        }
        emit(context, line);
    }
    snprintf(line, sizeof(line),
             "Essai long %s : %d relevés, %d échecs, %d sans réponse, %d redémarrages",
             long_state.active ? "en cours" : "fini", states, failed, missed, restarts);
    emit(context, line);
}

static const page_t PAGES[] = {
    {"/", write_status}, {"/records", write_records}, {"/journal", write_journal}, {NULL, NULL}};

static int cmd_journal(int argc, char **argv)
{
    write_journal(print_line, NULL);
    write_status(print_line, NULL);
    return 0;
}

static int cmd_records(int argc, char **argv)
{
    write_records(print_line, NULL);
    return 0;
}

// Le mot de passe est lu sans écho : il n'apparaît ni à l'écran, ni dans le journal (SEC-03).
static int cmd_wifi(int argc, char **argv)
{
    char password[65];
    size_t length = 0;
    if (argc < 2) {
        network_print_state();
        return 0;
    }
    printf("Mot de passe :\n");
    fflush(stdout);
    for (int c = getchar(); c != '\n' && c != '\r'; c = getchar()) {
        if (c == EOF) {
            vTaskDelay(pdMS_TO_TICKS(20));
        } else if (length < sizeof(password) - 1) {
            password[length++] = c;
        }
    }
    password[length] = '\0';
    esp_err_t error = network_save(argv[1], password);
    memset(password, 0, sizeof(password));
    printf("wifi : %s. Redémarrer le Metro pour se connecter.\n", esp_err_to_name(error));
    return error != ESP_OK;
}

static int cmd_clock(int argc, char **argv)
{
    if (refuse_if_busy()) {
        return 1;
    }
    double seconds = argc > 1 ? strtod(argv[1], NULL) : 0;
    if (seconds >= CLOCK_MINIMUM) {
        set_now((int64_t)(seconds * 1000));
    }
    say("Heure du Metro : %" PRId64 " ms", now_ms());
    return 0;
}

static plug_advert_t best;

static void on_advert(const plug_advert_t *advert)
{
    if (best.rssi == 0 || advert->rssi > best.rssi) {
        best = *advert;
    }
}

static int cmd_scan(int argc, char **argv)
{
    if (refuse_if_busy()) {
        return 1;
    }
    memset(&best, 0, sizeof(best));
    plug_link_disconnect();
    if (plug_link_scan(SCAN_MS, on_advert) != ESP_OK || best.rssi == 0) {
        printf("scan : aucune prise\n");
        return 1;
    }
    target = best.address;
    has_target = true;
    printf("scan : %s, %d dBm\n", best.name[0] ? best.name : "prise sans nom", best.rssi);
    return 0;
}

// La console retire les guillemets : on écrit le JSON avec des apostrophes.
static int cmd_rpc(int argc, char **argv)
{
    static char params[512], response[6144];
    if (argc < 2 || refuse_if_busy()) {
        return 1;
    }
    params[0] = '\0';
    for (int i = 2; i < argc; i++) {
        strlcat(params, i > 2 ? " " : "", sizeof(params));
        strlcat(params, argv[i], sizeof(params));
    }
    for (char *c = params; *c; c++) {
        *c = *c == '\'' ? '"' : *c;
    }
    esp_err_t error = has_target ? plug_link_connect(&target, PLUG_LINK_OPEN) : ESP_ERR_INVALID_STATE;
    if (error == ESP_OK) {
        error = plug_link_call(argv[1], params[0] ? params : NULL, response, sizeof(response));
        printf("%s\n", response);
    }
    plug_link_disconnect();
    printf("%s : %s\n", argv[1], esp_err_to_name(error));
    return error != ESP_OK;
}

static const esp_console_cmd_t COMMANDS[] = {
    {.command = "scan", .help = "Cherche la prise la plus proche", .func = cmd_scan},
    {.command = "clock", .help = "clock [secondes Unix] : met le Metro à l'heure", .func = cmd_clock},
    {.command = "rpc", .help = "rpc Switch.Set {'id':0,'on':true}", .func = cmd_rpc},
    {.command = "journal", .help = "Réaffiche les dernières lignes", .func = cmd_journal},
    {.command = "records", .help = "Relevés du dernier essai long, gardés en flash",
     .func = cmd_records},
    {.command = "wifi", .help = "wifi <nom> : enregistre le réseau, puis demande son mot de passe",
     .func = cmd_wifi},
    {.command = "stop", .help = "Arrête l'essai en cours", .func = cmd_stop},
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
    journal_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(plug_link_init());
    trial_init(&PORT, &target);
    load_long();
    xTaskCreate(work, "trial", WORKER_STACK, NULL, 5, &worker);

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    config.prompt = "schedule>";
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
    for (int i = 0; i < TRIAL_COUNT; i++) {
        const esp_console_cmd_t command = {
            .command = TRIALS[i].name, .help = TRIALS[i].help, .func = cmd_trial};
        ESP_ERROR_CHECK(esp_console_cmd_register(&command));
    }
    printf("Prêt : plug_schedule\n");
    busy = long_state.active;
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
    // Avant une reprise, on laisse au serveur de temps le temps de répondre.
    network_start(PAGES, TIME_WAIT_MS);
    if (long_state.active) {
        target = long_state.address;
        has_target = true;
        xTaskNotifyGive(worker);
    }
}
