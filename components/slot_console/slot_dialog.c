// SPDX-License-Identifier: MPL-2.0
#include "slot_dialog.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "line_input.h"

static const char HELP[] = "slots : la liste des plages\n"
                           "slots add 14:00 15:30 : ajouter une plage. Le nom est demandé ensuite\n"
                           "slots rename 2 : renommer la plage 2\n"
                           "slots remove 2 : retirer la plage 2\n";

// Le nom se saisit à part : la ligne de commande d'ESP-IDF perd les lettres accentuées.
static bool ask_name(const slot_dialog_port_t *port, char name[SLOT_NAME_SIZE])
{
    line_input_t input;
    line_input_start(&input, name, SLOT_NAME_SIZE, false);
    port->write("Nom : ");
    line_state_t state;
    do {
        char echo[4];
        state = line_input_add(&input, port->read_character(), echo);
        port->write(echo);
    } while (state == LINE_READING);
    port->write("\n");
    if (state == LINE_TOO_LONG) {
        port->write(slot_entry_text(SLOT_REFUSED_NAME));
        port->write("\n");
    } else if (state == LINE_CANCELLED) {
        port->write("Rien n'est changé.\n");
    }
    return state == LINE_DONE;
}

static void write_list(const slot_dialog_port_t *port)
{
    program_t program = port->read_program();
    for (int i = 0; i < program.count; i++) {
        const slot_t *slot = &program.slots[i];
        char line[80];
        snprintf(line, sizeof(line), "%d : %s, de %d:%02d à %d:%02d\n", i + 1, slot->name, slot->span.start / 60,
                 slot->span.start % 60, slot->span.end / 60, slot->span.end % 60);
        port->write(line);
    }
}

void slot_dialog_run(const slot_dialog_port_t *port, int argc, char **argv)
{
    const char *verb = argc > 1 ? argv[1] : "";
    bool list = argc == 1, add = argc == 4 && !strcmp(verb, "add"), rename = argc == 3 && !strcmp(verb, "rename"),
         remove = argc == 3 && !strcmp(verb, "remove");
    if (!list && !add && !rename && !remove) {
        port->write(HELP);
        return;
    }
    // Avant la saisie du nom, pour que le contrôleur ne s'endorme pas pendant ce temps.
    if (!port->start_mode(MODE_ENTRY)) {
        port->write("Le contrôleur est occupé, ou le WiFi de la prise est actif. Recommencer dans une minute.\n");
        return;
    }
    char name[SLOT_NAME_SIZE];
    if (!list && (remove || ask_name(port, name))) {
        // « 2x » donne 2, et un mot donne 0, donc une plage qui n'existe pas.
        int slot = atoi(argv[2]) - 1;
        slot_result_t result = add      ? slot_entry_add(port->change, argv[2], argv[3], name)
                               : rename ? slot_entry_rename(port->change, slot, name)
                                        : slot_entry_remove(port->change, slot);
        port->write(slot_entry_text(result));
        port->write("\n");
    }
    write_list(port);
    port->end_mode();
}
