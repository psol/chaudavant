// SPDX-License-Identifier: MPL-2.0
#include "slot_command.h"

#include <stdio.h>

#include "esp_console.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "main_loop.h"
#include "slot_dialog.h"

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

static const slot_dialog_port_t PORT = {read_character,     write_text,   start_technical_mode,
                                        end_technical_mode, read_program, change_slots};

static int run(int argc, char **argv)
{
    slot_dialog_run(&PORT, argc, argv);
    return 0;
}

esp_err_t slot_command_register(void)
{
    const esp_console_cmd_t command = {
        .command = "slots",
        .help = "Montre les plages, en ajoute (add 14:00 15:30), en renomme (rename 2) ou en retire (remove 2)",
        .func = run,
    };
    return esp_console_cmd_register(&command);
}
