// SPDX-License-Identifier: MPL-2.0
#include "slots.h"

bool span_is_valid(span_t span)
{
    return span.start >= 0 && span.end <= DAY_END && span.end - span.start >= SLOT_MIN &&
           span.start % SLOT_STEP == 0 && span.end % SLOT_STEP == 0;
}

span_t span_with_start(span_t initial, int start)
{
    int end = initial.end;
    if (end - start < SLOT_MIN) {
        if (start > DAY_END - SLOT_MIN) {
            start = DAY_END - SLOT_MIN;
        }
        end = start + initial.end - initial.start;
        if (end > DAY_END) {
            end = DAY_END;
        }
    }
    return (span_t){start, end};
}

span_t span_with_end(span_t initial, int end)
{
    // Pour une fin, minuit est la fin de la journée.
    if (end == 0) {
        end = DAY_END;
    }
    int start = initial.start;
    if (end - start < SLOT_MIN) {
        if (end < SLOT_MIN) {
            end = SLOT_MIN;
        }
        start = end - (initial.end - initial.start);
        if (start < 0) {
            start = 0;
        }
    }
    return (span_t){start, end};
}
