// SPDX-License-Identifier: MPL-2.0
#include "history.h"

#include <string.h>

void history_clear(history_t *history)
{
    *history = (history_t){0};
}

void history_add(history_t *history, change_t change)
{
    history->count = history->done;
    if (history->count == HISTORY_SIZE) {
        history->count--;
        memmove(&history->changes[0], &history->changes[1], history->count * sizeof(change_t));
    }
    history->changes[history->count++] = change;
    history->done = history->count;
}

change_t history_to_undo(const history_t *history)
{
    return history->done ? history->changes[history->done - 1] : (change_t){0};
}

change_t history_to_redo(const history_t *history)
{
    return history->done < history->count ? history->changes[history->done] : (change_t){0};
}

static void apply(program_t *program, change_t change, bool forward)
{
    if (change.kind == CHANGE_ACTIVE) {
        slot_set_active(program, change.slot, change.day, change.active == forward);
    } else if (change.kind == CHANGE_SPAN) {
        slot_set_span(program, change.slot, forward ? change.after : change.before);
    }
}

change_t history_undo(history_t *history, program_t *program)
{
    change_t change = history_to_undo(history);
    if (change.kind) {
        history->done--;
        apply(program, change, false);
    }
    return change;
}

change_t history_redo(history_t *history, program_t *program)
{
    change_t change = history_to_redo(history);
    if (change.kind) {
        history->done++;
        apply(program, change, true);
    }
    return change;
}
