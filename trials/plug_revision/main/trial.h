// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le déroulé de l'essai. Il ne dépend que de plug_link et de trial_port_t : il se vérifie sur l'hôte
// avec une prise simulée.

#include <stdbool.h>
#include <stdint.h>

#include "plug_link.h"

typedef struct {
    int64_t (*now_ms)(void);
    void (*wait_ms)(int ms);
    void (*say)(const char *format, ...) __attribute__((format(printf, 1, 2)));
    // Consigne à l'écran : deux lignes, majuscules sans accent.
    void (*show)(const char *first, const char *second);
} trial_port_t;

typedef struct {
    int checks, failures;
} trial_result_t;

// Fait tout l'essai. by_hand : avec le compteur, le bouton et la coupure de courant. false : il s'est arrêté avant la fin.
bool trial_run(const trial_port_t *port, const plug_address_t *address, bool by_hand, trial_result_t *result);
