// SPDX-License-Identifier: MPL-2.0
#pragma once

// Un échange complet avec la prise : la lire, la comparer au programme, la corriger s'il le faut, la relire (EXE-08). Les
// étapes sont dans exchange_request_t. Le firmware le lance dans une tâche à part, les tests directement.

#include "action.h"
#include "exchange.h"
#include "journal_event.h"
#include "network.h"
#include "plug_port.h"

typedef struct {
    plug_port_t port;
    // Lit le serveur de temps et corrige l'heure du contrôleur. Jamais pendant une liaison avec la prise.
    server_reading_t (*read_server)(void);
    // Dépose ACTION_CORRECTION_STARTED et attend l'effet `correct` de ce numéro. Faux si l'échange est abandonné.
    bool (*ask_agreement)(uint32_t number);
    bool (*is_abandoned)(uint32_t number);
    void (*post)(action_t action);
    void (*finish)(const exchange_report_t *report);
    void (*note)(const journal_event_t *event);
} plug_exchange_functions_t;

// `address` n'est lue que si une prise est demandée. NULL si elle n'est pas connue : la prise est alors inaccessible.
void plug_exchange_run(const exchange_request_t *request, const plug_address_t *address,
                       const plug_exchange_functions_t *functions);
