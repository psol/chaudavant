// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ajouter, renommer ou retirer une plage d'après des textes saisis (PLG-06, PLG-07). Commun à la console et au futur serveur web :
// chacun lit la saisie et montre le résultat à sa façon. Fonctions pures.
//
//     if (start_technical_mode(MODE_ENTRY)) {
//         slot_result_t result = slot_entry_add(change_slots, "14:00", "15:30", "Tigre");
//         <montrer slot_entry_text(result), puis read_program()>
//         end_technical_mode(); // Les changements partent à la prise. Le serveur web peut en faire plusieurs avant.
//     }

#include "action.h"
#include "exchange.h"
#include "program.h"

// Donne la demande à l'état et attend sa réponse : change_slots(), de la boucle principale. Les tests le remplacent.
typedef slot_result_t (*slot_change_t)(action_type_t type, const slot_request_t *request);

// Les heures s'écrivent « 9:00 », « 09:00 » ou « 24:00 ». `slot` est la place dans program_t, à partir de 0.
slot_result_t slot_entry_add(slot_change_t change, const char *start, const char *end, const char *name);
slot_result_t slot_entry_rename(slot_change_t change, int slot, const char *name);
slot_result_t slot_entry_remove(slot_change_t change, int slot);

// Une phrase pour l'utilisateur : c'est fait, ou la raison du refus.
const char *slot_entry_text(slot_result_t result);
