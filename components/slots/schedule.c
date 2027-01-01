// SPDX-License-Identifier: MPL-2.0
#include "schedule.h"

#include "local_time.h"

#define EVERY_DAY 0xfffffffeu // Du 1er au 31.

int day_to_send(const program_t *program, int minute)
{
    day_union_t today = day_union(program, 0);
    return !today.count || minute >= today.spans[today.count - 1].end ? 1 : 0;
}

static uint32_t day_bit(int32_t date)
{
    return 1u << day_of_month(date);
}

// Fin du dernier intervalle, avec sa suite après minuit si le lendemain commence à 0:00.
static int extended_end(const day_union_t *next, int end)
{
    return end == DAY_END && next->count && next->spans[0].start == 0 ? end + next->spans[0].end : end;
}

int minutes_left_on(const program_t *program, int minute)
{
    day_union_t today = day_union(program, 0), tomorrow = day_union(program, 1);
    for (int i = 0; i < today.count; i++) {
        if (minute >= today.spans[i].start && minute < today.spans[i].end) {
            return extended_end(&tomorrow, today.spans[i].end) - minute;
        }
    }
    return 0;
}

schedule_t schedule_for_day(const program_t *program, int day)
{
    day_union_t today = day_union(program, day), next = day_union(program, day + 1);
    int32_t date = program->today + day;
    // La veille est exclue : la journée ne s'exécute pas un jour trop tôt.
    uint32_t days = EVERY_DAY & ~day_bit(date - 1);
    schedule_t schedule = {0};
    for (int i = 0; i < today.count; i++) {
        int start = today.spans[i].start, end = extended_end(&next, today.spans[i].end);
        schedule.tasks[schedule.count++] =
            (schedule_task_t){.minute = start, .on = true, .duration = end - start, .days = days};
        if (end < DAY_END) {
            schedule.tasks[schedule.count++] = (schedule_task_t){.minute = end, .days = days};
            continue;
        }
        // En se répétant, l'extinction couperait la journée si elle est allumée à cette heure.
        // La durée de l'allumage suffit alors.
        int minute = end % DAY_END;
        if (union_is_on(&today, minute * 60)) {
            continue;
        }
        // L'extinction tombe un ou deux jours plus tard. Tous les jours d'avant sont exclus.
        uint32_t later = EVERY_DAY;
        for (int32_t before = date; before < date + end / DAY_END; before++) {
            later &= ~day_bit(before);
        }
        schedule.tasks[schedule.count++] = (schedule_task_t){.minute = minute, .days = later};
    }
    return schedule;
}

bool schedule_task_equal(schedule_task_t a, schedule_task_t b)
{
    return a.minute == b.minute && a.on == b.on && a.duration == b.duration && a.days == b.days;
}

static int count_of(const schedule_t *schedule, schedule_task_t wanted)
{
    int count = 0;
    for (int i = 0; i < schedule->count; i++) {
        count += schedule_task_equal(schedule->tasks[i], wanted);
    }
    return count;
}

bool schedule_equal(const schedule_t *a, const schedule_t *b)
{
    if (a->count != b->count) {
        return false;
    }
    for (int i = 0; i < a->count; i++) {
        if (count_of(a, a->tasks[i]) != count_of(b, a->tasks[i])) {
            return false;
        }
    }
    return true;
}
