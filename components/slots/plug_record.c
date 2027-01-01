// SPDX-License-Identifier: MPL-2.0
#include "plug_record.h"

#include "local_time.h"

bool plug_is_by_hand(const plug_record_t *record, plug_source_t source)
{
    return source == PLUG_SOURCE_BUTTON || (source == PLUG_SOURCE_BLUETOOTH && record->manual_order);
}

bool plug_is_explained_by_hand(const plug_record_t *record, int64_t utc, const plug_report_t *report)
{
    return plug_is_by_hand(record, report->source) ||
           (report->source == PLUG_SOURCE_INIT && !report->on && utc < record->off_until);
}

void plug_record_sent(plug_record_t *record, const program_t *program, int day, int32_t revision)
{
    day_union_t union_of_day = day_union(program, day);
    // Une journée sans plage active est finie dès qu'elle commence : la prise doit alors contenir la suivante.
    int end = union_of_day.count ? union_of_day.spans[union_of_day.count - 1].end : 0;
    record->sending = false;
    record->confirmed = true;
    record->date = program->today + day;
    record->schedule = schedule_for_day(program, day);
    record->revision = revision;
    record->useful_until = utc_from_local(record->date, end * 60);
}

void plug_record_gesture(plug_record_t *record, const program_t *program, int64_t utc,
                         const plug_report_t *report)
{
    if (report->source == PLUG_SOURCE_INIT) {
        return; // La prise a redémarré : elle ne sait plus rien du geste.
    }
    int left = minutes_left_on(program, local_from_utc(utc).second / 60);
    bool off = !report->on && left && plug_is_by_hand(record, report->source);
    record->off_until = off ? utc - utc % 60 + left * 60 : 0;
}
