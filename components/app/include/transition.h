// SPDX-License-Identifier: MPL-2.0
#pragma once

// La fonction de transition, seule à modifier l'état d'application. Elle le modifie sur place, sans le copier. Partout
// ailleurs, il est en lecture seule. Elle ne lit que ses paramètres, et rend des effets sans les exécuter. Ses tables
// sont dans specs/state_machine.md.

#include "app_state.h"

// Ce que la boucle principale donne avec l'action. Le rapport et la demande sont ses propres copies, lues dans les boîtes
// aux lettres : aucune autre tâche n'y touche.
typedef struct {
    instant_t now;
    const exchange_report_t *report; // Pour ACTION_EXCHANGE_DONE. Ignoré si son numéro n'est pas celui de l'action.
    const slot_request_t *request;   // Pour ACTION_SLOT_ADDED, ACTION_SLOT_RENAMED et ACTION_SLOT_REMOVED.
    bool name_fits; // Le nom demandé tient à l'écran (PLG-06) : seul le dessin sait le mesurer.
} transition_input_t;

// Ce que la boucle principale doit exécuter ensuite, dans cet ordre.
typedef struct {
    bool save_failed; // Noter au journal que l'enregistrement a échoué.
    bool save;        // Enregistrer app_saved() en flash.
    bool correct;     // Laisser l'échange corriger la prise. Après `save`, même s'il échoue : une coupure pendant la
                      // correction se reconnaît ainsi.
    bool abandon_exchange;
    uint32_t exchange; // Numéro de l'échange à corriger ou à abandonner. L'échange suivant ne doit pas l'exécuter.
    bool start_exchange; // Avec app_exchange_request().
    bool reply;       // Répondre à la console, qui a demandé un changement de plage.
    slot_result_t result;
    bool console_ready; // Un mode technique est commencé et aucun échange n'est en cours : la console peut agir.
    // Rendu tant que rien ne retient le contrôleur éveillé. À exécuter une fois l'écran dessiné.
    bool sleep;
    int sleep_seconds; // Jusqu'au prochain réveil (EXE-04).
} effects_t;

void transition(app_state_t *state, const action_t *action, const transition_input_t *input, effects_t *effects);
