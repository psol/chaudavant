// SPDX-License-Identifier: MPL-2.0
#include "lanes.h"

static int larger(int a, int b)
{
    return a > b ? a : b;
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

static bool overlap(const part_t *a, const part_t *b)
{
    return a->span.start < b->span.end && b->span.start < a->span.end;
}

// Le premier couloir libre en partant du trait, parmi les parties déjà placées.
static void choose_lane(part_t *parts, int count, int index, const bool *placed)
{
    for (bool taken = true; taken;) {
        taken = false;
        for (int i = 0; i < count && !taken; i++) {
            taken = placed[i] && parts[i].lane == parts[index].lane && overlap(&parts[i], &parts[index]);
        }
        parts[index].lane += taken;
    }
}

int find_parts(const program_t *program, const int order[SLOT_MAX], bool afternoon, part_t parts[SLOT_MAX])
{
    int count = 0, low = afternoon ? HALF_DAY : 0;
    for (int i = 0; i < program->count; i++) {
        span_t span = program->slots[order[i]].span;
        int start = larger(span.start - low, 0), end = smaller(span.end - low, HALF_DAY);
        if (start < end) {
            parts[count++] = (part_t){.slot = order[i], .span = {start, end},
                                      .crosses = span.start < HALF_DAY && span.end > HALF_DAY};
        }
    }
    // Celles qui passent midi se placent d'abord : la première peut ainsi traverser le trait.
    bool placed[SLOT_MAX] = {false};
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < count; i++) {
            if (parts[i].crosses == (pass == 0)) {
                choose_lane(parts, count, i, placed);
                placed[i] = true;
            }
        }
    }
    // Les plages liées par des chevauchements ont la même épaisseur, même si la première ne touche pas la dernière.
    for (int i = 0; i < count; i++) {
        parts[i].lanes = parts[i].lane + 1;
    }
    for (bool changed = true; changed;) {
        changed = false;
        for (int i = 0; i < count; i++) {
            for (int j = 0; j < count; j++) {
                if (overlap(&parts[i], &parts[j]) && parts[i].lanes < parts[j].lanes) {
                    parts[i].lanes = parts[j].lanes;
                    changed = true;
                }
            }
        }
    }
    return count;
}
