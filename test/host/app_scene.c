// SPDX-License-Identifier: MPL-2.0
#include "app_scene.h"

#include "deadline.h"
#include "local_time.h"
#include "plug_check.h"
#include "schedule.h"
#include "sim_clock.h"
#include "unity.h"

scene_t scene;

void scene_do(action_t action)
{
    app_state_t old = scene.state;
    if (action.type == ACTION_SERVER_READ && scene.clock_lost) {
        int64_t lost = scene.clock_lost;
        scene.clock_lost = 0;
        scene_shift_clock(lost);
    }
    transition_input_t input = {.now = scene.now, .report = &scene.report, .request = &scene.slot_request,
                                .name_fits = !scene.name_is_wide};
    transition(&scene.state, &action, &input, &scene.effects);
    if (scene.effects.save) {
        scene.flash = app_saved(&scene.state);
    }
    if (scene.effects.abandon_exchange) {
        TEST_ASSERT_EQUAL_UINT32(scene.request.number, scene.effects.exchange);
        scene.pending = false;
    }
    if (scene.effects.start_exchange) {
        TEST_ASSERT_FALSE_MESSAGE(scene.pending, "Deux échanges à la fois");
        scene.request = app_exchange_request(&scene.state);
        scene.pending = true;
        scene.exchanges++;
    }
    if (scene.check) {
        scene.check(&old, action.type);
    }
}

void scene_do_type(action_type_t type)
{
    scene_do((action_t){.type = type});
}

void scene_touch_slot(int slot)
{
    scene_do((action_t){.type = ACTION_SLOT, .slot = slot});
    scene_do_type(ACTION_LIFT);
}

void scene_touch_hour(int slot, bool end)
{
    scene_do((action_t){.type = ACTION_HOUR, .slot = slot, .end = end});
    scene_do_type(ACTION_LIFT);
}

void scene_turn_dial(int minute)
{
    scene_do_type(ACTION_DIAL);
    scene_do((action_t){.type = ACTION_DIAL_SHOWN, .minute = minute});
    scene_do_type(ACTION_LIFT);
}

void scene_touch_day(int day)
{
    scene_do((action_t){.type = ACTION_DAY, .day = day});
    scene_do_type(ACTION_LIFT);
}

void scene_touch_button(button_t button)
{
    view_t view = scene_view();
    uint32_t change = button == BUTTON_UNDO ? view.undo.number : button == BUTTON_REDO ? view.redo.number : 0;
    scene_do((action_t){.type = ACTION_BUTTON, .button = button, .change = change});
}

slot_result_t scene_request(action_type_t type, slot_request_t request)
{
    scene.slot_request = request;
    scene_do_type(type);
    TEST_ASSERT_TRUE_MESSAGE(scene.effects.reply, "La console n'a pas de réponse");
    return scene.effects.result;
}

// La prise ---------------------------------------------------------------------------------------------

static void switch_plug(bool on, plug_source_t source, int64_t off_at)
{
    scene.plug.on = on;
    scene.plug.source = source;
    scene.plug.off_at = on ? off_at : 0;
}

// Une minute de la prise : ses tâches, puis la fin d'une durée.
static void run_plug(int64_t utc)
{
    local_time_t local = local_from_utc(utc + scene.clock_lost); // Elle n'a pas perdu l'heure.
    if (scene.plug.off_at && utc >= scene.plug.off_at) {
        switch_plug(false, PLUG_SOURCE_TIMER, 0);
    }
    for (int i = 0; local.second % 60 == 0 && i < scene.plug.schedule.count; i++) {
        schedule_task_t task = scene.plug.schedule.tasks[i];
        if (task.minute == local.second / 60 && task.days >> day_of_month(local.date) & 1) {
            switch_plug(task.on, PLUG_SOURCE_TASK, utc + task.duration * 60);
        }
    }
}

void scene_press_plug_button(void)
{
    switch_plug(!scene.plug.on, PLUG_SOURCE_BUTTON, 0);
}

static plug_report_t read_plug(void)
{
    const scene_plug_t *plug = &scene.plug;
    return (plug_report_t){.schedule = plug->schedule,
                           .revision = plug->revision,
                           .on = plug->on,
                           .source = plug->source,
                           .has_time = true,
                           .time = scene.now.utc,
                           .seconds_left = plug->off_at ? plug->off_at - scene.now.utc : 0};
}

// Les étapes de exchange_request_t, sauf les horloges et les pannes.
void scene_answer(void)
{
    TEST_ASSERT_TRUE_MESSAGE(scene.pending, "Aucun échange en cours");
    const exchange_request_t *request = &scene.request;
    if (request->ask_server) {
        scene_do_type(ACTION_SERVER_READ);
    }
    TEST_ASSERT_FALSE_MESSAGE(scene.clock_lost, "La prise est lue sans connaître l'heure");
    scene.report = (exchange_report_t){.number = request->number, .utc = scene.now.utc};
    exchange_report_t *report = &scene.report;
    if (request->plug) {
        program_t program = request->program;
        program_t accepted = request->accepted;
        program_set_today(&program, local_from_utc(scene.now.utc).date);
        program_set_today(&accepted, program.today);
        int second = local_from_utc(scene.now.utc).second;
        plug_report_t before = read_plug();
        plug_result_t result = plug_result(plug_check(&program, &request->record, scene.now.utc, &before));
        bool fix = result == PLUG_TO_CORRECT || (result == PLUG_UNEXPLAINED && request->correct_unexplained);
        int day = day_to_send(&program, second / 60);
        schedule_t wanted = schedule_for_day(&program, day);
        day_union_t new_day = day_union(&program, 0), old_day = day_union(&accepted, 0);
        bool planned = union_is_on(&new_day, second), switches = planned != union_is_on(&old_day, second);
        bool output = switches || (fix && before.on != planned && before.source != PLUG_SOURCE_BUTTON &&
                                   !(before.source == PLUG_SOURCE_BLUETOOTH && request->record.manual_order));
        bool sends = fix && !schedule_equal(&wanted, &before.schedule);
        if (sends || output || request->order) {
            scene_do((action_t){.type = ACTION_CORRECTION_STARTED, .exchange = {.number = request->number}});
            TEST_ASSERT_TRUE(scene.effects.correct && scene.effects.save);
            TEST_ASSERT_EQUAL_UINT32(request->number, scene.effects.exchange);
        }
        if (sends) {
            if (!scene.plug.ignores_sending) {
                scene.plug.schedule = wanted;
            }
            scene.plug.revision += 4;
            report->sent = true;
            report->sent_day = day;
            report->sent_today = program.today;
        }
        int left = minutes_left_on(&program, second / 60);
        int64_t off_at = scene.now.utc - second % 60 + (left ? left * 60 : second % 60 + MANUAL_ON_MINUTES * 60);
        if (output) {
            switch_plug(planned, PLUG_SOURCE_BLUETOOTH, off_at);
            report->output = OUTPUT_PLANNED;
        }
        if (request->order) {
            switch_plug(request->order == ORDER_ON, PLUG_SOURCE_BLUETOOTH, off_at);
            report->output = OUTPUT_MANUAL;
        }
        report->switched = scene.plug.on != before.on;
        report->plug = read_plug();
    }
    scene.pending = false;
    scene_do((action_t){.type = ACTION_EXCHANGE_DONE, .exchange.number = report->number});
}

void scene_fail(bool server)
{
    TEST_ASSERT_TRUE_MESSAGE(scene.pending, "Aucun échange en cours");
    scene.pending = false;
    scene_do((action_t){.type = ACTION_EXCHANGE_FAILED,
                        .exchange = {.number = scene.request.number, .server = server}});
}

// Le temps ---------------------------------------------------------------------------------------------

static void advance(int64_t ms)
{
    int64_t before = scene.now.utc;
    scene.now.ms += ms;
    scene.now.utc += (scene.now.ms / 1000) - (scene.now.ms - ms) / 1000;
    for (int64_t utc = before + 1; utc <= scene.now.utc; utc++) {
        if (utc % 60 == 0 || utc == scene.plug.off_at) {
            run_plug(utc);
        }
    }
}

void scene_wait(int64_t ms)
{
    int64_t end = scene.now.ms + ms;
    while (scene.now.ms < end) {
        int64_t next = app_next_deadline(&scene.state);
        TEST_ASSERT_TRUE_MESSAGE(next > scene.now.ms, "Une échéance passée revient sans cesse");
        advance((next < end ? next : end) - scene.now.ms);
        if (scene.now.ms == next) {
            scene_do_type(ACTION_TIME);
        }
    }
}

void scene_wait_until(int hour, int minute)
{
    local_time_t local = local_from_utc(scene.now.utc);
    int64_t utc = utc_from_local(local.date, AT(hour, minute) * 60);
    if (utc <= scene.now.utc) {
        utc = utc_from_local(local.date + 1, AT(hour, minute) * 60);
    }
    scene_wait((utc - scene.now.utc) * 1000);
}

void scene_shift_clock(int64_t seconds)
{
    scene.now.utc += seconds;
    if (scene.plug.off_at) {
        scene.plug.off_at += seconds; // Une durée en cours ne dépend pas de l'heure.
    }
}

// Le début ---------------------------------------------------------------------------------------------

void scene_init(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    scene = (scene_t){.now = {.utc = sim_paris_ms(2027, 1, 13, 12, 0, 0) / 1000, .ms = 1000}};
    app_saved_t *flash = &scene.flash;
    program_t *program = &flash->program;
    program_set_today(program, local_from_utc(scene.now.utc).date);
    slot_add(program, "Tigre", (span_t){AT(9, 0), AT(11, 0)});
    slot_add(program, "Musique", (span_t){AT(18, 0), AT(19, 0)});
    slot_add(program, "Objectif", (span_t){AT(11, 30), AT(14, 0)});
    slot_add(program, "Long", (span_t){AT(15, 0), AT(16, 0)});
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(program, TIGRE, day, true);
        slot_set_active(program, MUSIQUE, day, true);
    }
    scene.plug = (scene_plug_t){.schedule = schedule_for_day(program, 0), .source = PLUG_SOURCE_TASK, .revision = 40};
    plug_record_sent(&flash->record, program, 0, scene.plug.revision);
    flash->accepted = *program;
    flash->provisioned = flash->reached = true;
    flash->contact_utc = scene.now.utc - 1800;
    flash->verified_at = flash->tried_at = scene.now.utc - 3600;
}

void scene_wake(action_type_t cause)
{
    scene.now.ms = 1000; // Le compteur repart à chaque démarrage.
    scene.pending = false;
    scene.state = app_state_start(&scene.flash, scene.now, !scene.clock_lost, 80);
    // Recalculée à chaque démarrage, l'alerte de batterie s'enregistre avec le premier échange.
    scene.flash.battery_low = scene.state.battery.low;
    // Les plages d'exemple aussi : d'ici là, chaque démarrage recrée les mêmes.
    scene.flash.program = scene.state.program;
    scene_do_type(cause);
}

view_t scene_view(void)
{
    return app_view(&scene.state);
}
