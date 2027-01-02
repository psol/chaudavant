// SPDX-License-Identifier: MPL-2.0
#include "fake_plug.h"

#include "local_time.h"
#include "plug_check.h"

static void switch_plug(fake_plug_t *plug, bool on, plug_source_t source, int64_t off_at)
{
    plug->on = on;
    plug->source = source;
    plug->off_at = on ? off_at : 0;
}

static void run_second(fake_plug_t *plug, int64_t utc)
{
    if (plug->off_at && utc >= plug->off_at) {
        switch_plug(plug, false, PLUG_SOURCE_TIMER, 0);
    }
    if (utc % 60) {
        return;
    }
    local_time_t local = local_from_utc(utc);
    for (int i = 0; i < plug->schedule.count; i++) {
        schedule_task_t task = plug->schedule.tasks[i];
        if (task.minute == local.second / 60 && task.days >> day_of_month(local.date) & 1) {
            switch_plug(plug, task.on, PLUG_SOURCE_TASK, utc + task.duration * 60);
        }
    }
}

void fake_plug_advance(fake_plug_t *plug, int64_t utc)
{
    for (int64_t second = plug->utc ? plug->utc + 1 : utc; second <= utc; second++) {
        run_second(plug, second);
    }
    plug->utc = utc;
}

void fake_plug_press(fake_plug_t *plug)
{
    switch_plug(plug, !plug->on, PLUG_SOURCE_BUTTON, 0);
}

static plug_report_t read_plug(const fake_plug_t *plug, int64_t utc)
{
    return (plug_report_t){.schedule = plug->schedule, .revision = plug->revision, .on = plug->on,
                           .source = plug->source, .has_time = true, .time = utc,
                           .seconds_left = plug->off_at ? plug->off_at - utc : 0};
}

// Ce que l'échange va faire.
typedef struct {
    program_t program;
    int day; // La journée que la prise doit contenir.
    schedule_t schedule;
    bool sends;
    bool switches, on; // Un ordre, et lequel.
} work_t;

static work_t find_work(const fake_plug_t *plug, const exchange_request_t *request, int64_t utc)
{
    local_time_t local = local_from_utc(utc);
    work_t work = {.program = request->program};
    program_t accepted = request->accepted;
    program_set_today(&work.program, local.date);
    program_set_today(&accepted, local.date);
    plug_report_t report = read_plug(plug, utc);
    plug_result_t result = plug_result(plug_check(&work.program, &request->record, utc, &report));
    bool fix = result == PLUG_TO_CORRECT || (result == PLUG_UNEXPLAINED && request->correct_unexplained);
    work.day = day_to_send(&work.program, local.second / 60);
    work.schedule = schedule_for_day(&work.program, work.day);
    work.sends = fix && !schedule_equal(&work.schedule, &plug->schedule);
    day_union_t now = day_union(&work.program, 0), before = day_union(&accepted, 0);
    bool planned = union_is_on(&now, local.second);
    // Un geste à la main est respecté, sauf si un changement de l'utilisateur agit tout de suite.
    work.switches = request->order || planned != union_is_on(&before, local.second) ||
                    (result == PLUG_UNEXPLAINED && fix && planned != plug->on);
    work.on = request->order ? request->order == ORDER_ON : planned;
    return work;
}

bool fake_plug_needs_correction(fake_plug_t *plug, const exchange_request_t *request, int64_t utc)
{
    fake_plug_advance(plug, utc);
    work_t work = find_work(plug, request, utc);
    return request->plug && (work.sends || work.switches);
}

exchange_report_t fake_plug_answer(fake_plug_t *plug, const exchange_request_t *request, int64_t utc)
{
    exchange_report_t report = {.number = request->number, .utc = utc};
    if (!request->plug) {
        return report;
    }
    fake_plug_advance(plug, utc);
    work_t work = find_work(plug, request, utc);
    if (work.sends) {
        plug->schedule = work.schedule;
        plug->revision++;
        report.sent = true;
        report.sent_day = work.day;
        report.sent_today = work.program.today;
    }
    if (work.switches) {
        int second = local_from_utc(utc).second, left = minutes_left_on(&work.program, second / 60);
        report.output = request->order ? OUTPUT_MANUAL : OUTPUT_PLANNED;
        report.switched = work.on != plug->on;
        switch_plug(plug, work.on, PLUG_SOURCE_BLUETOOTH, left ? utc - second % 60 + left * 60 : utc + 3600);
    }
    report.plug = read_plug(plug, utc);
    return report;
}
