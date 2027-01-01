// SPDX-License-Identifier: MPL-2.0
#include "paper_parts.h"

bool paper_init(const paper_events_t *events)
{
    return paper_screen_start(events) && paper_touch_start(events) && paper_wheel_start(events);
}
