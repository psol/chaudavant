// SPDX-License-Identifier: MPL-2.0
#include "plug_command.h"

#include <stdio.h>
#include <string.h>

#include "esp_console.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "main_loop.h"
#include "plug_dialog.h"
#include "plug_task.h"

#define POLL_MS 20

static char read_character(void)
{
    int character;
    while ((character = getchar()) == EOF) {
        clearerr(stdin);
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
    return character;
}

static void write_text(const char *text)
{
    fputs(text, stdout);
    fflush(stdout);
}

static void provisioned(const plug_address_t *address)
{
    post_action((action_t){.type = ACTION_PLUG_PROVISIONED, .plug = *address});
}

static const plug_dialog_port_t PORT = {read_character, write_text,  start_technical_mode, end_technical_mode,
                                        plug_is_known,  plug_search, plug_provision,       provisioned,
                                        plug_switch_wifi};

static int run(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "setup") == 0) {
        plug_dialog_provision(&PORT);
    } else if (argc == 3 && strcmp(argv[1], "wifi") == 0 && strcmp(argv[2], "on") == 0) {
        plug_dialog_wifi(&PORT, true);
    } else if (argc == 3 && strcmp(argv[1], "wifi") == 0 && strcmp(argv[2], "off") == 0) {
        plug_dialog_wifi(&PORT, false);
    } else {
        write_text("plug setup : mettre une prise en service ou la remplacer\n"
                   "plug wifi on : activer le WiFi de la prise, 30 minutes au plus\n"
                   "plug wifi off : le couper\n");
    }
    return 0;
}

esp_err_t plug_command_register(void)
{
    const esp_console_cmd_t command = {
        .command = "plug",
        .help = "Met une prise en service (setup), active ou coupe son WiFi (wifi on, wifi off)",
        .func = run,
    };
    return esp_console_cmd_register(&command);
}
