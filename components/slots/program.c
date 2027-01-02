// SPDX-License-Identifier: MPL-2.0
#include "program.h"

#include <string.h>

static bool exists(const program_t *program, int slot)
{
    return slot >= 0 && slot < program->count;
}

static bool name_is_valid(const char *name)
{
    return name[0] != '\0' && strlen(name) < SLOT_NAME_SIZE;
}

static bool name_is_taken(const program_t *program, const char *name, int except)
{
    for (int slot = 0; slot < program->count; slot++) {
        if (slot != except && strcmp(program->slots[slot].name, name) == 0) {
            return true;
        }
    }
    return false;
}

program_t program_new(void)
{
    // Elles ne se chevauchent pas et ne passent pas midi : un écran simple, avec le matin et l'après-midi.
    program_t program = {0};
    slot_add(&program, "Félix", (span_t){7 * 60, 8 * 60});
    slot_add(&program, "Caramel", (span_t){10 * 60 + 30, 11 * 60 + 30});
    slot_add(&program, "Moustache", (span_t){14 * 60, 18 * 60});
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(&program, 0, day, true);
    }
    return program;
}

slot_result_t slot_add(program_t *program, const char *name, span_t span)
{
    if (program->count >= SLOT_MAX) {
        return SLOT_REFUSED_FULL;
    }
    if (!name_is_valid(name)) {
        return SLOT_REFUSED_NAME;
    }
    if (name_is_taken(program, name, -1)) {
        return SLOT_REFUSED_TAKEN;
    }
    if (!span_is_valid(span)) {
        return SLOT_REFUSED_SPAN;
    }
    int slot = program->count++;
    program->slots[slot] = (slot_t){.span = span};
    strcpy(program->slots[slot].name, name);
    for (int day = 0; day < DAY_COUNT; day++) {
        program->active[day] &= ~(1u << slot);
    }
    return SLOT_OK;
}

slot_result_t slot_rename(program_t *program, int slot, const char *name)
{
    if (!exists(program, slot)) {
        return SLOT_REFUSED_UNKNOWN;
    }
    if (!name_is_valid(name)) {
        return SLOT_REFUSED_NAME;
    }
    if (name_is_taken(program, name, slot)) {
        return SLOT_REFUSED_TAKEN;
    }
    // Le nouveau nom peut être une partie de l'ancien.
    memmove(program->slots[slot].name, name, strlen(name) + 1);
    return SLOT_OK;
}

slot_result_t slot_set_span(program_t *program, int slot, span_t span)
{
    if (!exists(program, slot)) {
        return SLOT_REFUSED_UNKNOWN;
    }
    if (!span_is_valid(span)) {
        return SLOT_REFUSED_SPAN;
    }
    program->slots[slot].span = span;
    return SLOT_OK;
}

slot_result_t slot_remove(program_t *program, int slot)
{
    if (!exists(program, slot)) {
        return SLOT_REFUSED_UNKNOWN;
    }
    if (program->count <= SLOT_COUNT_MIN) {
        return SLOT_REFUSED_FEW;
    }
    program->count--;
    memmove(&program->slots[slot], &program->slots[slot + 1],
            (program->count - slot) * sizeof(program->slots[0]));
    program->slots[program->count] = (slot_t){0};
    // Les bits des plages suivantes avancent aussi d'une place.
    unsigned before = (1u << slot) - 1;
    for (int day = 0; day < DAY_COUNT; day++) {
        unsigned active = program->active[day];
        program->active[day] = (active & before) | (active >> 1 & ~before);
    }
    return SLOT_OK;
}

slot_result_t slot_set_active(program_t *program, int slot, int day, bool active)
{
    if (!exists(program, slot) || day < 0 || day >= DAY_COUNT) {
        return SLOT_REFUSED_UNKNOWN;
    }
    if (active) {
        program->active[day] |= 1u << slot;
    } else {
        program->active[day] &= ~(1u << slot);
    }
    return SLOT_OK;
}

bool slot_is_active(const program_t *program, int slot, int day)
{
    return exists(program, slot) && day >= 0 && day < DAY_COUNT && (program->active[day] >> slot & 1);
}

bool program_equal(const program_t *a, const program_t *b)
{
    if (a->count != b->count || memcmp(a->active, b->active, sizeof a->active)) {
        return false;
    }
    for (int slot = 0; slot < a->count; slot++) {
        const slot_t *x = &a->slots[slot], *y = &b->slots[slot];
        if (strcmp(x->name, y->name) || x->span.start != y->span.start || x->span.end != y->span.end) {
            return false;
        }
    }
    return true;
}

static bool comes_after(span_t a, span_t b)
{
    return a.start != b.start ? a.start > b.start : a.end > b.end;
}

void slot_order(const program_t *program, int order[SLOT_MAX])
{
    // Tri par insertion : à heures égales, l'ordre de création est gardé.
    for (int slot = 0; slot < program->count; slot++) {
        int place = slot;
        for (; place && comes_after(program->slots[order[place - 1]].span, program->slots[slot].span);
             place--) {
            order[place] = order[place - 1];
        }
        order[place] = slot;
    }
}

void program_set_today(program_t *program, int32_t today)
{
    int32_t passed = today - program->today;
    if (passed == 0 || passed == -1) {
        return;
    }
    bool was_unknown = !program->today;
    program->today = today;
    if (passed < 0 || was_unknown) {
        return;
    }
    for (int day = 0; day < DAY_COUNT; day++) {
        program->active[day] = passed < DAY_COUNT - day ? program->active[day + passed] : 0;
    }
}

static day_union_t merge(const span_t *spans, int count)
{
    span_t sorted[SLOT_MAX];
    for (int i = 0; i < count; i++) {
        int place = i;
        for (; place && sorted[place - 1].start > spans[i].start; place--) {
            sorted[place] = sorted[place - 1];
        }
        sorted[place] = spans[i];
    }
    day_union_t merged = {0};
    for (int i = 0; i < count; i++) {
        span_t *last = merged.count ? &merged.spans[merged.count - 1] : 0;
        if (last && sorted[i].start <= last->end) {
            if (sorted[i].end > last->end) {
                last->end = sorted[i].end;
            }
        } else {
            merged.spans[merged.count++] = sorted[i];
        }
    }
    return merged;
}

day_union_t day_union(const program_t *program, int day)
{
    span_t spans[SLOT_MAX];
    int count = 0;
    for (int slot = 0; slot < program->count; slot++) {
        if (slot_is_active(program, slot, day)) {
            spans[count++] = program->slots[slot].span;
        }
    }
    return merge(spans, count);
}

bool union_is_on(const day_union_t *day, int second)
{
    for (int i = 0; i < day->count; i++) {
        if (second >= day->spans[i].start * 60 && second < day->spans[i].end * 60) {
            return true;
        }
    }
    return false;
}
