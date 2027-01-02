// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce qu'il faut pour parler à la prise. Le Bluetooth le fournit dans le firmware, la prise simulée dans les tests.
// Chaque fonction attend la fin de ce qu'elle fait, dans une limite de temps.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "action.h"

typedef struct {
    bool (*connect)(const plug_address_t *address);
    void (*disconnect)(void); // Sans effet si la liaison est déjà coupée.
    // Envoie un message JSON-RPC de Shelly. `params` est un objet JSON, ou NULL. La réponse, complète et terminée par un
    // zéro, peut contenir un refus de la prise. Faux si la liaison a coupé : on ne sait pas si l'ordre est exécuté.
    bool (*call)(const char *method, const char *params, char *response, size_t size);
    int64_t (*now_ms)(void); // Heure du contrôleur, en millisecondes depuis 1970, UTC.
    void (*wait_ms)(int ms);
} plug_port_t;
