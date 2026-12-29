// SPDX-License-Identifier: MPL-2.0
#include "plan.h"

bool plan_is_active(const plan_t *plan, int day, int slot)
{
    return plan->active[day] >> slot & 1;
}

span_t plan_span(const plan_t *plan, int day, int slot)
{
    return day == 0 && plan->today_frozen ? plan->today[slot] : plan->slots[slot];
}

void plan_order(const plan_t *plan, int day, int *slots, int count)
{
    for (int slot = 0; slot < count; slot++) {
        span_t span = plan_span(plan, day, slot);
        int place = slot;
        for (; place; place--) {
            span_t before = plan_span(plan, day, slots[place - 1]);
            if (before.start < span.start ||
                (before.start == span.start && before.end <= span.end)) {
                break;
            }
            slots[place] = slots[place - 1];
        }
        slots[place] = slot;
    }
}

schedule_t plan_union(const plan_t *plan, int day)
{
    schedule_t sorted = {0}, merged = {0};
    for (int slot = 0; slot < MAX_SLOTS; slot++) {
        span_t span = plan_span(plan, day, slot);
        if (!plan_is_active(plan, day, slot) || span.end <= span.start) {
            continue;
        }
        int place = sorted.count++;
        for (; place && sorted.spans[place - 1].start > span.start; place--) {
            sorted.spans[place] = sorted.spans[place - 1];
        }
        sorted.spans[place] = span;
    }
    for (int i = 0; i < sorted.count; i++) {
        span_t span = sorted.spans[i];
        span_t *last = merged.count ? &merged.spans[merged.count - 1] : 0;
        if (last && span.start <= last->end) {
            last->end = span.end > last->end ? span.end : last->end;
        } else {
            merged.spans[merged.count++] = span;
        }
    }
    return merged;
}

int plan_plug_day(const plan_t *plan, int now)
{
    schedule_t today = plan_union(plan, 0);
    return today.count && today.spans[today.count - 1].end > now ? 0 : 1;
}

int plan_shown_day(const plan_t *plan, int now)
{
    schedule_t today = plan_union(plan, 0);
    return today.count && now < today.spans[today.count - 1].end + DAY_AFTER ? 0 : 1;
}

bool schedule_equal(const schedule_t *a, const schedule_t *b)
{
    if (a->count != b->count) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        if (a->spans[i].start != b->spans[i].start || a->spans[i].end != b->spans[i].end) {
            return false;
        }
    }
    return true;
}

bool plan_is_running(const plan_t *plan, int slot, int now)
{
    span_t span = plan_span(plan, 0, slot);
    return plan_is_active(plan, 0, slot) && span.start <= now && now < span.end;
}
