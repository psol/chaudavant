// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que la boucle principale reçoit des autres tâches. Le firmware le fait avec FreeRTOS, dans main_loop.c. Les tests
// le remplacent.

#include <stddef.h>

#include "action.h"
#include "app_state.h"
#include "exchange.h"
#include "journal_note.h"

size_t inbox_take(action_t *actions, size_t max);
bool inbox_is_ready(void);
// Ce que voit celui qui saisit, à la console ou plus tard dans le navigateur : il peut agir dans ce mode technique, et voici une
// copie du programme et de la prise en service. MODE_NONE s'il doit attendre. Voir start_technical_mode().
void inbox_set_entry(technical_mode_t mode, const app_state_t *state);
// La demande qui accompagne ACTION_SLOT_ADDED, ACTION_SLOT_RENAMED ou ACTION_SLOT_REMOVED. Faux s'il n'y en a pas.
bool inbox_read_slot_request(slot_request_t *request);
// À appeler après inbox_set_entry() : celui qui attend cette réponse relit ensuite le programme.
void inbox_answer_slot_request(slot_result_t result);
// La copie du dernier rapport. Faux s'il n'y en a pas.
bool inbox_read_report(exchange_report_t *report);
// Le plus ancien événement à noter au journal. Faux s'il n'y en a pas.
bool inbox_take_note(journal_note_t *note);
