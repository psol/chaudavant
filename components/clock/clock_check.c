// SPDX-License-Identifier: MPL-2.0
#include "clock_check.h"

#include "plug_check.h"

// Vrai si `duration` secondes ont passé. Une date future est fausse : l'horloge a reculé depuis.
static bool is_older(int64_t date, int64_t utc, int64_t duration)
{
    return utc < date || utc - date >= duration;
}

void clock_record_reading(clock_record_t *record, bool answered, int64_t utc)
{
    record->tried_at = utc;
    if (answered) {
        record->known = true;
        record->verified_at = utc;
    }
}

bool clock_is_verified(const clock_record_t *record, int64_t utc)
{
    return record->known && !is_older(record->verified_at, utc, CLOCK_VERIFIED_DURATION);
}

bool clock_reading_is_due(const clock_record_t *record, int64_t utc)
{
    if (!record->known) {
        return true;
    }
    return is_older(record->verified_at, utc, CLOCK_READ_AGE) &&
           is_older(record->tried_at, utc, CLOCK_RETRY_DELAY);
}

plug_time_action_t plug_time_action(const clock_record_t *record, int64_t utc, const plug_report_t *report,
                                    server_answer_t answer, plug_sync_t sync)
{
    if (!record->known) {
        return answer == SERVER_NOT_ASKED ? PLUG_TIME_ASK_SERVER : PLUG_TIME_KEEP;
    }
    if (!report->has_time) {
        return PLUG_TIME_SET;
    }
    int64_t gap = report->time - utc;
    if (gap > PLUG_CLOCK_TOLERANCE || gap < -PLUG_CLOCK_TOLERANCE) {
        return answer == SERVER_NOT_ASKED ? PLUG_TIME_ASK_SERVER
               : answer == SERVER_ANSWERED ? PLUG_TIME_SET
                                           : PLUG_TIME_KEEP;
    }
    bool useful = sync == PLUG_SYNC_SUMMER_TIME ||
                  (sync == PLUG_SYNC_DAILY && clock_is_verified(record, utc));
    return useful ? PLUG_TIME_SET : PLUG_TIME_KEEP;
}
