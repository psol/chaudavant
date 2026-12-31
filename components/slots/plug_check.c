// SPDX-License-Identifier: MPL-2.0
#include "plug_check.h"

#include "local_time.h"

#define KNOWN_CAUSES                                                                           \
    (PLUG_OUTDATED | PLUG_SEND_INTERRUPTED | PLUG_LATE | PLUG_POWER_CUT | PLUG_CLOCK_CONFLICT | \
     PLUG_SUMMER_TIME)
#define UNKNOWN_CAUSES (PLUG_SCHEDULE_CHANGED | PLUG_SCHEDULE_MISTAKEN | PLUG_STATE_UNKNOWN)

// Vrai si un changement prévu est si proche que la prise peut l'avoir fait, ou pas encore.
// Minuit compte toujours : la fin d'hier et le début de demain ne sont pas dans `today`.
static bool near_change(const day_union_t *today, int second)
{
    if (second <= PLUG_CLOCK_TOLERANCE || second >= DAY_END * 60 - PLUG_CLOCK_TOLERANCE) {
        return true;
    }
    for (int i = 0; i < today->count; i++) {
        int from_start = second - today->spans[i].start * 60;
        int from_end = second - today->spans[i].end * 60;
        if ((from_start >= -PLUG_CLOCK_TOLERANCE && from_start <= PLUG_CLOCK_TOLERANCE) ||
            (from_end >= -PLUG_CLOCK_TOLERANCE && from_end <= PLUG_CLOCK_TOLERANCE)) {
            return true;
        }
    }
    return false;
}

static unsigned check_schedule(const program_t *program, const plug_record_t *record, int64_t utc, int minute,
                               const plug_report_t *report)
{
    if (record->sending) {
        return PLUG_SEND_INTERRUPTED;
    }
    schedule_t expected = schedule_for_day(program, day_to_send(program, minute));
    if (!report->foreign_tasks && schedule_equal(&expected, &report->schedule)) {
        return 0;
    }
    if (!record->confirmed) {
        return PLUG_OUTDATED;
    }
    if (!report->foreign_tasks && schedule_equal(&record->schedule, &report->schedule)) {
        return utc > record->useful_until + PLUG_SYNC_DELAY_MAX ? PLUG_LATE : PLUG_OUTDATED;
    }
    return report->revision != record->revision ? PLUG_SCHEDULE_CHANGED : PLUG_SCHEDULE_MISTAKEN;
}

static unsigned check_time(int64_t utc, const plug_report_t *report)
{
    if (!report->has_time) {
        return PLUG_POWER_CUT;
    }
    int64_t gap = report->time - utc;
    return gap > PLUG_CLOCK_TOLERANCE || gap < -PLUG_CLOCK_TOLERANCE ? PLUG_CLOCK_CONFLICT : 0;
}

unsigned plug_check(const program_t *program, const plug_record_t *record, int64_t utc,
                    const plug_report_t *report)
{
    int second = local_from_utc(utc).second;
    unsigned causes =
        check_schedule(program, record, utc, second / 60, report) | check_time(utc, report);

    day_union_t today = day_union(program, 0);
    if (near_change(&today, second) || report->on == union_is_on(&today, second)) {
        return causes;
    }
    // La sortie contredit le programme.
    bool restarted = report->source == PLUG_SOURCE_INIT;
    if (plug_is_by_hand(record, report->source) || (restarted && !report->on && utc < record->off_until)) {
        return causes | PLUG_GESTURE;
    }
    if (restarted) {
        // L'heure a pu être remise avant que la liaison coupe.
        return causes | PLUG_POWER_CUT;
    }
    if (causes & KNOWN_CAUSES) {
        return causes;
    }
    return causes | (summer_time_started_today(utc) ? PLUG_SUMMER_TIME : PLUG_STATE_UNKNOWN);
}

plug_result_t plug_result(unsigned causes)
{
    return causes & UNKNOWN_CAUSES ? PLUG_UNEXPLAINED
           : causes & KNOWN_CAUSES ? PLUG_TO_CORRECT
           : causes & PLUG_GESTURE ? PLUG_ACCEPTED
                                   : PLUG_IN_SYNC;
}

bool plug_is_incident(unsigned causes)
{
    return causes & ~(PLUG_OUTDATED | PLUG_GESTURE);
}
