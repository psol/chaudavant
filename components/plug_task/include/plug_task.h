// SPDX-License-Identifier: MPL-2.0
#pragma once

// La tâche qui parle à la prise, en Bluetooth. Elle est seule à le faire : il n'y a donc jamais deux échanges à la fois. Ce
// qu'on lui demande se copie dans une boîte aux lettres, voir specs/design.md, « Tâches et synchronisation ».
//
//     main_loop_init(&functions); // Avec plug_start_exchange, plug_allow_correction et plug_abandon_exchange.
//     plug_task_start();
//
// Le firmware a besoin des réglages de NimBLE de trials/plug_exchange/sdkconfig.defaults : sans serveur GATT, la prise
// refuse toute écriture.

#include <stdbool.h>
#include <stdint.h>

#include "exchange.h"
#include "provisioning.h"

// NVS doit être initialisé : la prise mise en service y est retenue. Faux si le Bluetooth ne démarre pas.
bool plug_task_start(void);

// Pour la boucle principale. Aucune de ces fonctions n'attend.
void plug_start_exchange(const exchange_request_t *request);
void plug_allow_correction(uint32_t number);
void plug_abandon_exchange(uint32_t number);

// Pour la console, pendant un mode technique : aucun échange n'est alors en cours. Elles attendent la fin de l'opération. Ne
// pas les appeler de deux tâches à la fois.
bool plug_is_known(void); // Une prise est déjà en service.
int plug_search(found_plug_t found[PLUG_FOUND_MAX]); // Nombre de prises à portée.
// `on_step` est appelée dans la tâche de l'appelant.
provisioning_result_t plug_provision(const plug_address_t *address, void (*on_step)(provisioning_step_t step));
bool plug_switch_wifi(bool enabled);
