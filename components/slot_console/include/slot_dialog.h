// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que fait la commande `slots`. Le dialogue ne connaît ni la console, ni la boucle principale : le port les fournit.

#include <stdbool.h>

#include "slot_entry.h"

typedef struct {
    char (*read_character)(void); // Attend un caractère.
    void (*write)(const char *text);
    bool (*start_mode)(technical_mode_t mode); // Comme start_technical_mode().
    void (*end_mode)(void);
    program_t (*read_program)(void);
    slot_change_t change;
} slot_dialog_port_t;

// Les mots de la commande, le premier étant `slots`.
void slot_dialog_run(const slot_dialog_port_t *port, int argc, char **argv);
