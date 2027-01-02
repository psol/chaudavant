// SPDX-License-Identifier: MPL-2.0
#include "network_command.h"

#include <stdio.h>

#include "esp_console.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "network_dialog.h"

#define POLL_MS 20

static network_dialog_port_t port;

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

static int run(int argc, char **argv)
{
    network_dialog_run(&port);
    return 0;
}

esp_err_t network_command_register(const network_command_functions_t *functions)
{
    port = (network_dialog_port_t){.read_character = read_character,
                                   .write = write_text,
                                   .start_mode = functions->start_mode,
                                   .end_mode = functions->end_mode,
                                   .save = network_save,
                                   .read_server = functions->read_server};
    const esp_console_cmd_t command = {
        .command = "wifi",
        .help = "Relie le contrôleur au WiFi de la maison, pour lire l'heure",
        .func = run,
    };
    return esp_console_cmd_register(&command);
}
