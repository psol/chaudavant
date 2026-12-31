// SPDX-License-Identifier: MPL-2.0
#pragma once

// Suivi d'un essai par le WiFi de la maison : pages en lecture seule et heure exacte. Sans réseau
// enregistré, le WiFi reste coupé et les essais fonctionnent quand même.

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef void (*emit_t)(void *context, const char *line);

typedef struct {
    const char *path;  // NULL à la fin du tableau.
    void (*write)(emit_t emit, void *context);
} page_t;

// Attend l'heure exacte, au plus wait_ms, si un réseau est enregistré.
void network_start(const page_t *pages, int wait_ms);
bool network_has_time(void);
esp_err_t network_save(const char *name, const char *password);
void network_print_state(void);

// Réseau temporaire que la prise rejoint, sans internet. network_share écrit les paramètres de
// WiFi.SetConfig : ils contiennent le mot de passe, à ne jamais afficher (SEC-03).
bool network_share(char *params, size_t size);
bool network_wait_guest(int timeout_ms);
void network_unshare(void);
