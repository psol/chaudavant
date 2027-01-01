// SPDX-License-Identifier: MPL-2.0
#include "journal_note.h"

void journal_note_copy(journal_note_t *note, const journal_event_t *event)
{
    *note = (journal_note_t){.event = *event};
    if (event->kind == JOURNAL_SYNC) {
        note->program = *event->sync.program;
        note->record = *event->sync.record;
        note->report = *event->sync.report;
    } else if (event->kind == JOURNAL_SENDING) {
        note->program = *event->sending.program;
    }
}

const journal_event_t *journal_note_event(journal_note_t *note)
{
    if (note->event.kind == JOURNAL_SYNC) {
        note->event.sync.program = &note->program;
        note->event.sync.record = &note->record;
        note->event.sync.report = &note->report;
    } else if (note->event.kind == JOURNAL_SENDING) {
        note->event.sending.program = &note->program;
    }
    return &note->event;
}
