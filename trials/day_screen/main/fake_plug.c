// SPDX-License-Identifier: MPL-2.0
#include "fake_plug.h"

#include "local_time.h"

typedef struct {
    program_t program;
    int day; // La journée que la prise doit contenir.
    schedule_t schedule;
    bool on;
    int minutes_left;
} wanted_t;

static wanted_t find_wanted(const exchange_request_t *request, int64_t utc)
{
    local_time_t local = local_from_utc(utc);
    wanted_t wanted = {.program = request->program};
    program_set_today(&wanted.program, local.date);
    wanted.day = day_to_send(&wanted.program, local.second / 60);
    wanted.schedule = schedule_for_day(&wanted.program, wanted.day);
    day_union_t today = day_union(&wanted.program, 0);
    wanted.on = request->order ? request->order == ORDER_ON : union_is_on(&today, local.second);
    wanted.minutes_left = minutes_left_on(&wanted.program, local.second / 60);
    return wanted;
}

bool fake_plug_needs_correction(const fake_plug_t *plug, const exchange_request_t *request, int64_t utc)
{
    wanted_t wanted = find_wanted(request, utc);
    return request->plug &&
           (request->order || wanted.on != plug->on || !schedule_equal(&wanted.schedule, &plug->schedule));
}

exchange_report_t fake_plug_answer(fake_plug_t *plug, const exchange_request_t *request, int64_t utc)
{
    exchange_report_t report = {.number = request->number, .utc = utc};
    if (!request->plug) {
        return report;
    }
    wanted_t wanted = find_wanted(request, utc);
    report.sent = !schedule_equal(&wanted.schedule, &plug->schedule);
    report.sent_day = wanted.day + wanted.program.today - request->program.today;
    report.switched = wanted.on != plug->on;
    report.output = request->order ? OUTPUT_MANUAL : report.switched ? OUTPUT_PLANNED : OUTPUT_UNTOUCHED;
    plug->schedule = wanted.schedule;
    plug->revision += report.sent;
    plug->on = wanted.on;
    int minutes = wanted.minutes_left ? wanted.minutes_left : 60;
    report.plug = (plug_report_t){.schedule = plug->schedule, .revision = plug->revision, .on = plug->on,
                                  .source = PLUG_SOURCE_BLUETOOTH, .has_time = true, .time = utc,
                                  .seconds_left = plug->on ? minutes * 60 - utc % 60 : 0};
    return report;
}
