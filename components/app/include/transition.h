// SPDX-License-Identifier: MPL-2.0
#pragma once

// La fonction de transition, seule à modifier l'état d'application. Elle le modifie sur place, sans le copier. Partout
// ailleurs, il est en lecture seule. Elle ne lit que ses paramètres, et rend des effets sans les exécuter. Ses tables
// sont dans specs/state_machine.md.

#include "app_state.h"

// Ce que la boucle principale doit exécuter ensuite, dans cet ordre.
typedef struct {
    bool save_failed; // Noter au journal que l'enregistrement a échoué.
    bool save;        // Enregistrer app_saved() en flash.
    bool correct;     // Laisser l'échange corriger la prise. Après `save`, même s'il échoue : une coupure pendant la
                      // correction se reconnaît ainsi.
    bool abandon_exchange;
    bool start_exchange; // Avec app_exchange_request().
    bool reply;       // Répondre à la console, qui a demandé un changement de plage.
    slot_result_t result;
    bool console_ready; // Un mode technique est commencé et aucun échange n'est en cours : la console peut agir.
    // Rendu tant que rien ne retient le contrôleur éveillé. À exécuter une fois l'écran dessiné.
    bool sleep;
    int sleep_seconds; // Jusqu'au prochain réveil (EXE-04).
} effects_t;

void transition(app_state_t *state, const action_t *action, instant_t now, effects_t *effects);
