// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le dialogue de mise en service (SRV-04). Il ne connaît ni la console, ni le Bluetooth : le port les fournit.

#include <stdbool.h>

#include "action.h"
#include "plug_port.h"
#include "provisioning.h"

typedef struct {
    char (*read_character)(void); // Attend un caractère.
    void (*write)(const char *text);
    bool (*start_mode)(technical_mode_t mode); // Comme start_technical_mode().
    void (*end_mode)(void);
    bool (*has_plug)(void); // Une prise est déjà en service.
    int (*search)(found_plug_t found[PLUG_FOUND_MAX]);
    // Retient aussi l'adresse de la prise, si tout a réussi.
    provisioning_result_t (*provision)(const plug_address_t *address, void (*on_step)(provisioning_step_t step));
    void (*provisioned)(void); // Le dit à l'état : ACTION_PLUG_PROVISIONED.
    bool (*switch_wifi)(bool enabled);
} plug_dialog_port_t;

void plug_dialog_provision(const plug_dialog_port_t *port);
void plug_dialog_wifi(const plug_dialog_port_t *port, bool enabled);
