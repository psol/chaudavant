// SPDX-License-Identifier: MPL-2.0
#include "plug_scene.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deadline.h"
#include "local_time.h"
#include "saved_state.h"
#include "schedule.h"
#include "unity.h"

#define PLUG_OFF_HOURS 49 // Une durée de prise dépasse rarement une journée, jamais deux.

plug_scene_t plug_scene;

int64_t plug_scene_utc(void)
{
    return (sim_clock_ms(&plug_scene.clock) + plug_scene.shift_ms) / 1000;
}

static instant_t instant(void)
{
    return (instant_t){.utc = plug_scene_utc(), .ms = 1000 + sim_clock_us(&plug_scene.clock) / 1000};
}

// La boucle principale ---------------------------------------------------------------------------------

static void apply(action_t action)
{
    transition_input_t input = {.now = instant(), .report = &plug_scene.report};
    effects_t *effects = &plug_scene.effects;
    transition(&plug_scene.state, &action, &input, effects);
    if (effects->save) {
        plug_scene.flash = app_saved(&plug_scene.state);
    }
    if (effects->abandon_exchange) {
        plug_scene.abandoned = effects->exchange;
    }
    if (effects->start_exchange) {
        TEST_ASSERT_FALSE_MESSAGE(plug_scene.pending, "Deux échanges à la fois");
        plug_scene.request = app_exchange_request(&plug_scene.state);
        plug_scene.pending = true;
    }
}

// Les échéances arrivent aussi pendant un échange.
static void run_deadlines(void)
{
    while (!plug_scene.off && instant().ms >= app_next_deadline(&plug_scene.state)) {
        apply((action_t){.type = ACTION_TIME});
    }
}

// Ce dont l'échange a besoin ----------------------------------------------------------------------------

static sim_plug_t *linked;

static bool connect(const plug_address_t *address)
{
    TEST_ASSERT_NULL_MESSAGE(linked, "Deux liaisons à la fois");
    linked = &plug_scene.plugs[address->value[0]];
    return sim_plug_connect(linked);
}

static void disconnect(void)
{
    if (linked) {
        sim_plug_disconnect(linked);
        linked = NULL;
    }
}

static bool is_abandoned(uint32_t number)
{
    return number && plug_scene.abandoned == number;
}

static bool call(const char *method, const char *params, char *response, size_t size)
{
    char request[700];
    int length = snprintf(request, sizeof(request), "{\"id\":7,\"src\":\"test\",\"method\":\"%s\"%s%s}", method,
                          params ? ",\"params\":" : "", params ? params : "");
    TEST_ASSERT_LESS_THAN_INT(512, length); // Ce que le firmware sait envoyer.
    TEST_ASSERT_NOT_NULL(linked);
    if (plug_scene.on_call) {
        plug_scene.on_call(method);
    }
    if (is_abandoned(plug_scene.request.number)) {
        return false; // Comme dans le firmware.
    }
    bool answered = sim_plug_call(linked, request, response, size) == SIM_PLUG_ANSWERED;
    if (plug_scene.check_safety && strcmp(sim_plug_source(linked), "button") != 0) {
        TEST_ASSERT_TRUE_MESSAGE(sim_plug_goes_off_within(linked, PLUG_OFF_HOURS), method);
    }
    run_deadlines();
    return answered;
}

static int64_t now_ms(void)
{
    return sim_clock_ms(&plug_scene.clock) + plug_scene.shift_ms;
}

static void wait_ms(int ms)
{
    sim_clock_advance(&plug_scene.clock, ms);
    run_deadlines();
}

static server_reading_t read_server(void)
{
    TEST_ASSERT_NULL_MESSAGE(linked, "WiFi et Bluetooth ensemble");
    plug_scene.server_count++;
    sim_clock_advance(&plug_scene.clock, 3000);
    if (!plug_scene.server_answers) {
        return (server_reading_t){.result = plug_scene.server_failure, .time = plug_scene_utc()};
    }
    int64_t correction = plug_scene.clock_known ? -plug_scene.shift_ms / 1000 : 0;
    plug_scene.shift_ms = 0;
    plug_scene.clock_known = true;
    return (server_reading_t){NETWORK_OK, plug_scene_utc(), correction};
}

static bool ask_agreement(uint32_t number)
{
    plug_scene.correction_count++;
    apply((action_t){.type = ACTION_CORRECTION_STARTED, .exchange.number = number});
    bool agreed = plug_scene.effects.correct && plug_scene.effects.exchange == number;
    TEST_ASSERT_TRUE(agreed || is_abandoned(number));
    return agreed;
}

static void post(action_t action)
{
    plug_scene.failure_count += action.type == ACTION_EXCHANGE_FAILED;
    apply(action);
}

static void finish(const exchange_report_t *report)
{
    plug_scene.report = *report;
    apply((action_t){.type = ACTION_EXCHANGE_DONE, .exchange.number = report->number});
}

static void note(const journal_event_t *event)
{
    plug_scene.noted[event->kind]++;
    if (event->kind == JOURNAL_SYNC) {
        plug_scene.causes |= event->sync.causes;
    } else if (event->kind == JOURNAL_ERROR) {
        snprintf(plug_scene.error, sizeof(plug_scene.error), "%s", event->error);
    }
    char line[JOURNAL_LINE_SIZE];
    TEST_ASSERT_GREATER_THAN(0, journal_line(event, line));
}

const plug_port_t PLUG_SCENE_PORT = {connect, disconnect, call, now_ms, wait_ms};

static void run_exchanges(void)
{
    const plug_exchange_functions_t functions = {
        PLUG_SCENE_PORT, read_server, ask_agreement, is_abandoned, post, finish, note,
    };
    for (int count = 0; plug_scene.pending; count++) {
        TEST_ASSERT_LESS_THAN_INT_MESSAGE(4, count, "Les échanges ne s'arrêtent plus");
        plug_scene.exchange_count++;
        plug_scene.pending = false;
        exchange_request_t request = plug_scene.request;
        plug_exchange_run(&request, &functions);
        TEST_ASSERT_NULL_MESSAGE(linked, "La liaison reste ouverte");
    }
}

// Les gestes et le temps --------------------------------------------------------------------------------

void plug_scene_do(action_t action)
{
    apply(action);
    run_exchanges();
}

void plug_scene_do_type(action_type_t type)
{
    plug_scene_do((action_t){.type = type});
}

// Réveille l'écran s'il le faut, puis ouvre ou ferme la feuille.
static void show_sheet(bool open)
{
    if (!plug_scene.state.screen.unlocked) {
        plug_scene_do_type(ACTION_WHEEL_UP);
    }
    if ((plug_scene.state.control.kind == CONTROL_SHEET) != open) {
        plug_scene_do_type(open ? ACTION_WHEEL_UP : ACTION_WHEEL_DOWN);
    }
}

static void touch(action_t action)
{
    plug_scene_do(action);
    plug_scene_do_type(ACTION_LIFT);
}

void plug_scene_order(button_t button)
{
    show_sheet(true);
    touch((action_t){.type = ACTION_BUTTON, .button = button});
}

void plug_scene_toggle(int slot)
{
    show_sheet(false);
    touch((action_t){.type = ACTION_SLOT, .slot = slot});
}

void plug_scene_wait(int64_t ms)
{
    int64_t end = instant().ms + ms;
    while (!plug_scene.off && instant().ms < end) {
        int64_t next = app_next_deadline(&plug_scene.state), now = instant().ms;
        next = next < end ? next : end;
        if (next > now) {
            sim_clock_advance(&plug_scene.clock, next - now);
        }
        run_deadlines();
        run_exchanges();
    }
    if (instant().ms < end) {
        sim_clock_advance(&plug_scene.clock, end - instant().ms);
    }
}

void plug_scene_go_to(int hour, int minute)
{
    sim_date_t date = sim_paris_date(sim_clock_ms(&plug_scene.clock));
    int64_t ms = sim_paris_ms(date.year, date.month, date.day, hour, minute, 0);
    if (ms <= sim_clock_ms(&plug_scene.clock)) {
        ms = sim_paris_ms(date.year, date.month, date.day + 1, hour, minute, 0);
    }
    plug_scene_wait(ms - sim_clock_ms(&plug_scene.clock));
}

void plug_scene_stop(void)
{
    plug_scene.off = true;
}

void plug_scene_restart(action_type_t cause)
{
    plug_scene.off = false;
    plug_scene.pending = false;
    char *text = saved_state_write(&plug_scene.flash); // Comme en flash.
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_TRUE_MESSAGE(saved_state_read(text, strlen(text), &plug_scene.flash), text);
    free(text);
    plug_scene.state = app_state_start(&plug_scene.flash, instant(), plug_scene.clock_known, 80);
    plug_scene_do_type(cause);
}

void plug_scene_forget_notes(void)
{
    memset(plug_scene.noted, 0, sizeof(plug_scene.noted));
    plug_scene.causes = 0;
}

view_t plug_scene_view(void)
{
    return app_view(&plug_scene.state);
}

void plug_scene_intrude(int plug, const char *method, const char *params)
{
    char request[700], response[2000];
    snprintf(request, sizeof(request), "{\"id\":1,\"src\":\"autre\",\"method\":\"%s\",\"params\":%s}", method, params);
    sim_plug_connect(&plug_scene.plugs[plug]);
    TEST_ASSERT_EQUAL_INT(SIM_PLUG_ANSWERED,
                          sim_plug_call(&plug_scene.plugs[plug], request, response, sizeof(response)));
    TEST_ASSERT_NULL_MESSAGE(strstr(response, "\"error\""), response);
    sim_plug_disconnect(&plug_scene.plugs[plug]);
}

// Le début ----------------------------------------------------------------------------------------------

void plug_scene_init_new(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    plug_scene = (plug_scene_t){.clock_known = true, .server_answers = true, .server_failure = NETWORK_SERVER_SILENT};
    linked = NULL;
    sim_clock_init(&plug_scene.clock, sim_paris_ms(2027, 1, 13, 8, 0, 0));
    for (int i = 0; i < 2; i++) {
        sim_plug_init(&plug_scene.plugs[i], &plug_scene.clock);
        plug_scene.plugs[i].connect_ms = SIM_PLUG_REAL_CONNECT_MS;
        plug_scene.plugs[i].call_ms = SIM_PLUG_REAL_CALL_MS;
    }
    program_t *program = &plug_scene.flash.program;
    program_set_today(program, local_from_utc(plug_scene_utc()).date);
    slot_add(program, "Tigre", (span_t){AT(9, 0), AT(10, 0)});
    slot_add(program, "Glacier", (span_t){AT(9, 30), AT(11, 0)});
    slot_add(program, "Musique", (span_t){AT(18, 0), AT(19, 0)});
    slot_add(program, "Objectif", (span_t){AT(12, 0), AT(14, 0)});
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(program, TIGRE, day, true);
        slot_set_active(program, GLACIER, day, true);
        slot_set_active(program, MUSIQUE, day, true);
    }
    plug_scene.flash.verified_at = plug_scene.flash.tried_at = plug_scene_utc() - 3600;
    plug_scene.check_safety = true;
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
}

static void ignore_step(provisioning_step_t step)
{
    (void)step;
}

void plug_scene_init(void)
{
    plug_scene_init_new();
    const plug_address_t FIRST = {0};
    TEST_ASSERT_EQUAL_INT(PROVISIONING_DONE, provision_plug(&PLUG_SCENE_PORT, &FIRST, ignore_step));
    plug_scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = MODE_PROVISIONING});
    plug_scene_do((action_t){.type = ACTION_PLUG_PROVISIONED, .plug = FIRST});
    plug_scene_do_type(ACTION_MODE_ENDED);
    TEST_ASSERT_TRUE(plug_scene.state.plug.record.confirmed);
    plug_scene_wait(MINUTE_MS);
    plug_scene_forget_notes();
    plug_scene.exchange_count = plug_scene.correction_count = plug_scene.server_count = 0;
    sim_plug_clear_changes(&plug_scene.plugs[0]);
}
