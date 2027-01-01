// SPDX-License-Identifier: MPL-2.0
#pragma once

// Un événement du journal à faire passer d'une tâche à l'autre. Une synchronisation donne des adresses : on copie aussi
// ce qu'elles désignent.

#include "journal_event.h"

typedef struct {
    journal_event_t event;
    program_t program;
    plug_record_t record;
    plug_report_t report;
} journal_note_t;

void journal_note_copy(journal_note_t *note, const journal_event_t *event);
// À appeler après chaque copie de `note` : l'événement désigne alors les données de cette copie.
const journal_event_t *journal_note_event(journal_note_t *note);
