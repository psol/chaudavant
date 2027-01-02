// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'enregistrement en flash, dans une seule entrée de NVS : après une coupure de courant, on retrouve l'ancien état entier ou le
// nouveau, jamais un mélange. nvs_flash_init() doit avoir réussi. Ne jamais effacer NVS : elle contient aussi le réseau WiFi et la
// calibration du toucher.

#include "app_state.h"

typedef enum {
    SAVED_STATE_READ,
    SAVED_STATE_NONE, // Contrôleur neuf.
    SAVED_STATE_UNREADABLE,
} saved_state_result_t;

// Donne des zéros si rien n'est lu : main_loop_start_t les attend, avec `saved_is_unreadable`.
saved_state_result_t saved_state_load(app_saved_t *saved);
bool saved_state_save(const app_saved_t *saved);
