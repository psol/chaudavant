// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que la boucle principale reçoit des autres tâches. Le firmware le fait avec FreeRTOS, dans main_loop.c. Les tests
// le remplacent.

#include <stddef.h>

#include "action.h"
#include "exchange.h"
#include "journal_note.h"

size_t inbox_take(action_t *actions, size_t max);
bool inbox_is_ready(void);
// Dit à la console si elle peut agir, voir start_technical_mode().
void inbox_set_console_ready(bool ready);
// La copie du dernier rapport. Faux s'il n'y en a pas.
bool inbox_read_report(exchange_report_t *report);
// Le plus ancien événement à noter au journal. Faux s'il n'y en a pas.
bool inbox_take_note(journal_note_t *note);
