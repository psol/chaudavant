// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire des tickets #18 et #19. Il assemble les composants du produit, avec la vraie prise et le vrai serveur de temps. Le
// M5Paper a son écran, le Metro n'en a pas : la console remplace alors le toucher et la molette. Le déroulé est dans README.md.
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "controller_clock.h"
#include "display.h"
#include "esp_attr.h"
#include "esp_console.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "journal_event.h"
#include "local_time.h"
#include "main_loop.h"
#include "network_command.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "plug_command.h"
#include "plug_task.h"
#include "saved_state_store.h"
#include "slot_command.h"
#include "web.h"

#define CHARGE 80
#define NAMES {"Tigre", "Glacier", "Musique", "Objectif", "Long"}

#define WEB_ALONE 0x77656221

static main_loop_start_t start;
static RTC_NOINIT_ATTR uint32_t next_mode; // WEB_ALONE : ce démarrage ne sert que la page.

static instant_t now(void)
{
    return (instant_t){.utc = controller_clock_now(), .ms = esp_timer_get_time() / 1000};
}

// La mémoire interne : tout ce que le Bluetooth et le WiFi utilisent. `lowest` est le pire moment depuis le démarrage.
static void print_memory(const char *when)
{
    const uint32_t INTERNAL = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    printf("MEMORY %s: free %u, largest %u, lowest %u, external %u\n", when, (unsigned)heap_caps_get_free_size(INTERNAL),
           (unsigned)heap_caps_get_largest_free_block(INTERNAL), (unsigned)heap_caps_get_minimum_free_size(INTERNAL),
           (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

static void note_refusal(size_t size, uint32_t caps, const char *function)
{
    esp_rom_printf("MEMORY REFUSED %u bytes, caps %x, %s\n", (unsigned)size, (unsigned)caps, function);
}

// Le JSON prend de la mémoire interne pendant un instant : `lowest` le montre s'il fait un nouveau minimum.
static bool save_state(const app_saved_t *saved)
{
    int64_t start_us = esp_timer_get_time();
    bool done = saved_state_save(saved);
    printf("SAVED %s in %d ms, %d slots\n", done ? "well" : "BADLY", (int)((esp_timer_get_time() - start_us) / 1000),
           saved->program.count);
    print_memory("after saving");
    return done;
}

static void write_journal(const journal_event_t *event)
{
    static char line[JOURNAL_LINE_SIZE];
    journal_line(event, line);
    printf("JOURNAL %s", line);
    display_write_journal(event);
    print_memory("after an event");
}

static void sleep_now(int seconds)
{
    printf("SLEEP for %d s\n", seconds); // Reste éveillé, pour la console. La synchronisation périodique a quand même lieu.
}

static void start_exchange(const exchange_request_t *request)
{
    printf("EXCHANGE %" PRIu32 "%s%s\n", request->number, request->ask_server ? ", server" : "",
           request->plug ? ", plug" : "");
    print_memory("before the exchange");
    plug_start_exchange(request);
}

static void correct(uint32_t number)
{
    printf("CORRECT %" PRIu32 "\n", number);
    plug_allow_correction(number);
}

static void abandon(uint32_t number)
{
    printf("ABANDONED %" PRIu32 "\n", number);
    plug_abandon_exchange(number);
}

// Commandes ----------------------------------------------------------------------------------------------

static void tap(action_t action)
{
    post_action(action);
    post_action((action_t){.type = ACTION_LIFT});
}

static int cmd_wheel(int argc, char **argv)
{
    bool down = argc > 1 && strcmp(argv[1], "down") == 0;
    post_action((action_t){.type = down ? ACTION_WHEEL_DOWN : ACTION_WHEEL_UP});
    return 0;
}

static int cmd_press(int argc, char **argv)
{
    static const struct {
        const char *name;
        button_t button;
    } BUTTONS[] = {{"on", BUTTON_TURN_ON},     {"off", BUTTON_TURN_OFF}, {"back", BUTTON_TURN_BACK_ON},
                   {"retry", BUTTON_RETRY}, {"lock", BUTTON_LOCK}};
    for (size_t i = 0; argc > 1 && i < sizeof(BUTTONS) / sizeof(BUTTONS[0]); i++) {
        if (strcmp(argv[1], BUTTONS[i].name) == 0) {
            tap((action_t){.type = ACTION_BUTTON, .button = BUTTONS[i].button});
            return 0;
        }
    }
    printf("press on|off|back|retry|lock\n");
    return 1;
}

static int cmd_slot(int argc, char **argv)
{
    tap((action_t){.type = ACTION_SLOT, .slot = argc > 1 ? atoi(argv[1]) : 0});
    return 0;
}

// Remplace les plages. Redémarre comme un réveil : l'enregistrement de la
// boucle principale n'est pas protégé contre une autre tâche.
static int cmd_plan(int argc, char **argv)
{
    static const char *const SLOT_NAMES[] = NAMES;
    static app_saved_t saved;
    saved_state_load(&saved);
    saved.program = (program_t){.today = local_from_utc(controller_clock_now()).date};
    for (int i = 1; i < argc && i <= SLOT_MAX; i++) {
        int from_hour, from_minute, to_hour, to_minute;
        if (sscanf(argv[i], "%d:%d-%d:%d", &from_hour, &from_minute, &to_hour, &to_minute) != 4 ||
            slot_add(&saved.program, SLOT_NAMES[i - 1],
                     (span_t){from_hour * 60 + from_minute, to_hour * 60 + to_minute}) != SLOT_OK) {
            printf("plan 9:00-10:15 11:00-12:00.   multiples of 5 minutes, 15 at least. A final dot: no day.\n");
            return 1;
        }
        for (int day = 0; argv[i][strlen(argv[i]) - 1] != '.' && day < DAY_COUNT; day++) {
            slot_set_active(&saved.program, i - 1, day, true);
        }
    }
    saved_state_save(&saved);
    esp_restart();
}

static int cmd_shift(int argc, char **argv)
{
    settimeofday(&(struct timeval){.tv_sec = controller_clock_now() + (argc > 1 ? atoi(argv[1]) : 0)}, NULL);
    return 0;
}

static int cmd_clock(int argc, char **argv)
{
    local_time_t local = local_from_utc(controller_clock_now());
    printf("CLOCK %" PRId64 " %02d:%02d:%02d\n", controller_clock_now(),
           local.second / 3600, local.second / 60 % 60, local.second % 60);
    print_memory("now");
    return 0;
}

static int cmd_trace(int argc, char **argv)
{
    esp_log_level_set("plug_link", argc > 1 && strcmp(argv[1], "off") == 0 ? ESP_LOG_INFO : ESP_LOG_DEBUG);
    return 0;
}

static int cmd_web(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "alone") == 0) {
        next_mode = WEB_ALONE;
        esp_restart();
    }
    if (!start_technical_mode(MODE_PROVISIONING)) {
        printf("FAILED: an exchange is still running\n");
        return 1;
    }
    web_run(print_memory);
    end_technical_mode();
    return 0;
}

// Un enregistrement abîmé, pour voir ce qu'en fait le démarrage. Ne touche à rien d'autre en flash.
static int cmd_spoil(int argc, char **argv)
{
    nvs_handle_t nvs;
    ESP_ERROR_CHECK(nvs_open("state", NVS_READWRITE, &nvs));
    ESP_ERROR_CHECK(nvs_set_blob(nvs, "json", "{\"program\"", 10));
    ESP_ERROR_CHECK(nvs_commit(nvs));
    nvs_close(nvs);
    esp_restart();
}

static int cmd_restart(int argc, char **argv)
{
    esp_restart();
}

static bool start_entry(void)
{
    return start_technical_mode(MODE_ENTRY);
}

static void start_console(void)
{
    static const esp_console_cmd_t COMMANDS[] = {
        {.command = "wheel", .help = "wheel up|down", .func = cmd_wheel},
        {.command = "press", .help = "press on|off|back|retry|lock, in the sheet", .func = cmd_press},
        {.command = "slot", .help = "slot <n>: taps the name of a slot, from 0", .func = cmd_slot},
        {.command = "plan", .help = "plan 9:00-10:15 11:00-12:00. : replaces the slots, restarts", .func = cmd_plan},
        {.command = "shift", .help = "shift <seconds>: moves the controller clock", .func = cmd_shift},
        {.command = "clock", .help = "Time and free memory", .func = cmd_clock},
        {.command = "trace", .help = "trace on|off: messages exchanged with the plug", .func = cmd_trace},
        {.command = "web", .help = "web: serves a page beside the normal program. web alone: restarts to do only that", .func = cmd_web},
        {.command = "spoil", .help = "Damages the saved state, then restarts", .func = cmd_spoil},
        {.command = "restart", .help = "Restarts the board", .func = cmd_restart},
    };
    esp_console_repl_t *repl;
    esp_console_repl_config_t config = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    config.prompt = ">";
    config.task_stack_size = 8192;
#if CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
    esp_console_dev_usb_serial_jtag_config_t device = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&device, &config, &repl));
#else
    esp_console_dev_uart_config_t device = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&device, &config, &repl));
#endif
    for (size_t i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&COMMANDS[i]));
    }
    ESP_ERROR_CHECK(plug_command_register());
    ESP_ERROR_CHECK(slot_command_register());
    ESP_ERROR_CHECK(network_command_register(&(network_command_functions_t){start_entry, end_technical_mode, read_time_server}));
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
}

// À part, pour rendre la place que prend la vue sur la pile.
static __attribute__((noinline)) void measure(void)
{
    static app_state_t state;
    state = app_state_start(&start.saved, now(), start.clock_known, CHARGE);
    view_t view = app_view(&state);
    display_measure(&view);
}

void app_main(void)
{
    static const main_loop_functions_t FUNCTIONS = {now, save_state, display_show, start_exchange, correct, abandon, write_journal,
                                                    sleep_now};
    heap_caps_register_failed_alloc_callback(note_refusal);
    print_memory("at start");
    local_time_set_zone(TIMEZONE_PARIS);
    // Jamais effacée ici : elle contient le réseau WiFi.
    ESP_ERROR_CHECK(nvs_flash_init());
    if (next_mode == WEB_ALONE) { // Sans la boucle principale, ni l'écran : il garde son image.
        next_mode = 0;
        printf("plug_exchange, web server alone\n");
        main_loop_init(&FUNCTIONS); // Ses boîtes aux lettres, vides : aucune prise n'est connue.
        if (plug_task_start()) {
            web_run(print_memory);
        }
        esp_restart();
    }
    start.clock_known = controller_clock_start(NULL);
    start.charge = CHARGE;
    start.cause = ACTION_WOKEN_BY_WHEEL;
    static const char *const RESULTS[] = {"read", "none, new controller", "UNREADABLE"};
    saved_state_result_t result = saved_state_load(&start.saved);
    start.saved_is_unreadable = result == SAVED_STATE_UNREADABLE;
    printf("STATE %s\n", RESULTS[result]);
    measure(); // Avant la boucle, qui réserve la même place.
    main_loop_init(&FUNCTIONS);
    if (!display_start()) {
        printf("FAILED: no answer from the screen, the touch controller or the wheel\n");
        return;
    }
    print_memory("with the screen");
    if (!plug_task_start()) {
        printf("FAILED: no Bluetooth\n");
        return;
    }
    print_memory("with Bluetooth");
    start_console();
    // Le dernier contact dit si le firmware vivait encore quand la console s'est tue.
    printf("plug_exchange, plug %s, clock %s, last contact %" PRId64 "\n", start.saved.provisioned ? "known" : "unknown",
           start.clock_known ? "known" : "unknown", start.saved.contact_utc);
    main_loop_run(&start);
}
