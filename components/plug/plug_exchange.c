// SPDX-License-Identifier: MPL-2.0
#include "plug_exchange.h"

#include "durations.h"
#include "local_time.h"
#include "plug_check.h"
#include "plug_commands.h"

// Réglages.
#define ATTEMPTS 3        // Connexions de suite avant de dire que la prise ne répond pas.
#define RETRY_MS 1000     // Entre deux connexions.
#define CORRECTION_MAX 2  // Une correction, puis une seconde si la relecture n'est pas conforme.
#define DURATION_TOLERANCE 60 // En secondes, celle d'EXE-02.

// Les causes qui demandent de renvoyer la programmation.
#define SCHEDULE_CAUSES \
    (PLUG_OUTDATED | PLUG_LATE | PLUG_SEND_INTERRUPTED | PLUG_SCHEDULE_CHANGED | PLUG_SCHEDULE_MISTAKEN)

typedef enum {
    EXCHANGE_OVER,
    EXCHANGE_ABANDONED,
    EXCHANGE_CUT,         // La prise ne répond pas, ou plus. À reprendre au début.
    EXCHANGE_ASKS_SERVER, // Lire le serveur de temps, puis reprendre.
} outcome_t;

// Un ordre à donner à la sortie.
typedef struct {
    output_order_t kind; // OUTPUT_UNTOUCHED : aucun.
    bool on;
    int seconds; // Durée de l'allumage.
} output_plan_t;

// Ce qu'il faut corriger, d'après la dernière lecture.
typedef struct {
    bool allowed; // Faux pour un état inexpliqué que personne n'a demandé de corriger (EXE-06).
    bool send;
    int day;      // La journée que la prise doit contenir : 0 pour aujourd'hui, 1 pour demain,
    schedule_t schedule; // et sa programmation.
    bool set_time;
    bool trusts_clock; // Faux si les deux horloges se contredisent toujours.
    output_plan_t output;
} plan_t;

typedef struct {
    const exchange_request_t *request;
    const plug_exchange_functions_t *functions;
    clock_record_t clock;
    server_answer_t server;
    bool agreed; // La boucle principale a donné son accord.
    bool has_first, first_on; // La sortie avant tout ordre.
    // La dernière lecture, et le programme à sa date.
    plug_reading_t reading;
    int64_t utc;
    program_t program, accepted;
    plug_record_t record; // Suit ce que fait l'échange.
    unsigned causes;
    exchange_report_t report;
} exchange_t;

static const plug_port_t *port_of(const exchange_t *exchange)
{
    return &exchange->functions->port;
}

static int64_t now_utc(const exchange_t *exchange)
{
    return port_of(exchange)->now_ms() / 1000;
}

static void note(const exchange_t *exchange, journal_event_t event)
{
    event.utc = now_utc(exchange);
    event.temperature = JOURNAL_TEMPERATURE_UNKNOWN;
    event.battery = JOURNAL_BATTERY_UNKNOWN;
    exchange->functions->note(&event);
}

// Heure du contrôleur -----------------------------------------------------------------------------------

static void read_server(exchange_t *exchange)
{
    bool was_known = exchange->clock.known;
    server_reading_t reading = exchange->functions->read_server();
    bool answered = reading.result == NETWORK_OK;
    exchange->server = answered ? SERVER_ANSWERED : SERVER_SILENT;
    clock_record_reading(&exchange->clock, answered, reading.time);
    if (!answered) {
        note(exchange, (journal_event_t){.kind = JOURNAL_ERROR, .error = network_failure(reading.result)});
    }
    if (answered && (!was_known || reading.correction)) {
        note(exchange, (journal_event_t){.kind = JOURNAL_CLOCK,
                                         .clock = {.from_server = true,
                                                   .had_time = was_known,
                                                   .shift = was_known ? reading.correction : 0}});
    }
    exchange->functions->post((action_t){.type = answered ? ACTION_SERVER_READ : ACTION_SERVER_SILENT});
}

// Lecture et comparaison --------------------------------------------------------------------------------

// Met les deux programmes à la même date, sinon l'état prévu semblerait avoir changé.
static void set_date(exchange_t *exchange)
{
    exchange->utc = now_utc(exchange);
    int32_t today = local_from_utc(exchange->utc).date;
    program_set_today(&exchange->program, today);
    program_set_today(&exchange->accepted, today);
}

static bool read_plug(exchange_t *exchange)
{
    if (plug_read(port_of(exchange), &exchange->reading) != PLUG_DONE) {
        return false;
    }
    set_date(exchange);
    if (!exchange->has_first) {
        exchange->has_first = true;
        exchange->first_on = exchange->reading.report.on;
    }
    return true;
}

static void compare(exchange_t *exchange)
{
    const plug_report_t *report = &exchange->reading.report;
    exchange->causes = plug_check(&exchange->program, &exchange->record, exchange->utc, report);
    note(exchange, (journal_event_t){.kind = JOURNAL_SYNC,
                                     .sync = {.program = &exchange->program,
                                              .record = &exchange->record,
                                              .report = report,
                                              .causes = exchange->causes}});
}

// Décider -----------------------------------------------------------------------------------------------

static output_plan_t turn(output_order_t kind, bool on, int seconds)
{
    return (output_plan_t){.kind = kind, .on = on, .seconds = on ? seconds : 0};
}

// Le tableau de specs/design.md, « État de la sortie ».
static output_plan_t plan_output(const exchange_t *exchange, bool allowed, bool trusts_clock)
{
    const plug_report_t *report = &exchange->reading.report;
    const output_plan_t nothing = {.kind = OUTPUT_UNTOUCHED};
    int second = local_from_utc(exchange->utc).second;
    day_union_t today = day_union(&exchange->program, 0), before = day_union(&exchange->accepted, 0);
    bool planned = union_is_on(&today, second);
    int left = planned ? minutes_left_on(&exchange->program, second / 60) * 60 - second % 60 : 0;

    if (exchange->request->order) {
        return turn(OUTPUT_MANUAL, exchange->request->order == ORDER_ON, planned ? left : MANUAL_ON_MINUTES * 60);
    }
    if (!allowed) {
        return nothing;
    }
    if (report->on != planned) {
        if (planned != union_is_on(&before, second)) {
            return turn(OUTPUT_PLANNED, planned, left); // Le changement de l'utilisateur (SAI-11).
        }
        // Sans rien d'autre à corriger, la prise est à quelques secondes d'un changement prévu : elle le fera seule.
        bool has_cause = exchange->agreed || exchange->causes & ~PLUG_GESTURE;
        bool by_hand = plug_is_explained_by_hand(&exchange->record, exchange->utc, report);
        return trusts_clock && has_cause && !by_hand ? turn(OUTPUT_PLANNED, planned, left) : nothing;
    }
    int gap = left - report->seconds_left;
    bool right = gap >= -DURATION_TOLERANCE && gap <= DURATION_TOLERANCE;
    return planned && trusts_clock && !right ? turn(OUTPUT_PLANNED, true, left) : nothing;
}

// Faux s'il faut d'abord lire le serveur de temps.
static bool make_plan(const exchange_t *exchange, plan_t *plan)
{
    const plug_record_t *record = &exchange->record;
    plan->day = day_to_send(&exchange->program, local_from_utc(exchange->utc).second / 60);
    plan->schedule = schedule_for_day(&exchange->program, plan->day);
    // Seule exception pour un état inexpliqué : l'envoi normal de la journée suivante.
    bool due = !record->confirmed || !schedule_equal(&plan->schedule, &record->schedule);
    plan->allowed =
        plug_result(exchange->causes) != PLUG_UNEXPLAINED || due || exchange->request->correct_unexplained;
    plan->send = plan->allowed && exchange->causes & SCHEDULE_CAUSES;

    bool next_day = !record->confirmed || exchange->program.today + plan->day != record->date;
    plug_sync_t sync = summer_time_start(record->time_set_at, exchange->utc) ? PLUG_SYNC_SUMMER_TIME
                       : plan->send && next_day                              ? PLUG_SYNC_DAILY
                                                                             : PLUG_SYNC_ORDINARY;
    plug_time_action_t time =
        plug_time_action(&exchange->clock, exchange->utc, &exchange->reading.report, exchange->server, sync);
    if (time == PLUG_TIME_ASK_SERVER) {
        return false;
    }
    plan->set_time = plan->allowed && time == PLUG_TIME_SET;
    plan->trusts_clock = plan->set_time || !(exchange->causes & PLUG_CLOCK_CONFLICT);
    plan->output = plan_output(exchange, plan->allowed, plan->trusts_clock);
    return true;
}

// Corriger ----------------------------------------------------------------------------------------------

// Vrai si la prise répond encore. Un refus se note, et la relecture dira ce qu'il en est.
static bool is_linked(const exchange_t *exchange, plug_answer_t answer)
{
    if (answer == PLUG_REFUSED) {
        note(exchange, (journal_event_t){.kind = JOURNAL_ERROR, .error = "commande refusée par la prise"});
    }
    return answer != PLUG_LINK_LOST;
}

static bool set_time(exchange_t *exchange)
{
    const plug_port_t *port = port_of(exchange);
    plug_report_t *report = &exchange->reading.report;
    bool had_time = report->has_time;
    int64_t shift = exchange->utc - report->time;
    plug_answer_t answer = plug_set_time(port);
    if (answer == PLUG_DONE) {
        exchange->report.time_set = true;
        exchange->record.time_set_at = exchange->utc;
        note(exchange, (journal_event_t){.kind = JOURNAL_CLOCK,
                                         .clock = {.plug = true,
                                                   .from_server = exchange->server == SERVER_ANSWERED,
                                                   .had_time = had_time,
                                                   .shift = had_time ? shift : 0}});
        report->has_time = true;
        report->time = exchange->utc; // Les deux horloges avancent maintenant ensemble.
    }
    return is_linked(exchange, answer);
}

// Une prise remise à zéro a perdu son fuseau et rouvert son point d'accès (SEC-01).
static bool has_lost_settings(const exchange_t *exchange)
{
    const plug_report_t *report = &exchange->reading.report;
    local_time_t local = local_from_utc(report->time);
    int64_t offset = (int64_t)local.date * DAY_END * 60 + local.second - report->time;
    return !report->has_time || offset != exchange->reading.utc_offset;
}

static bool restore_settings(const exchange_t *exchange)
{
    return is_linked(exchange, plug_set_zone(port_of(exchange))) &&
           is_linked(exchange, plug_set_wifi(port_of(exchange), false));
}

// Les tâches de la prise et celles à écrire. Une tâche identique des deux côtés reste en place.
typedef struct {
    bool kept[SCHEDULE_TASK_MAX];    // Dans la prise.
    bool written[SCHEDULE_TASK_MAX]; // Dans la programmation.
    int count; // Nombre de tâches, une fois les nouvelles ajoutées et avant d'effacer.
} changes_t;

static changes_t find_changes(const plug_reading_t *reading, const schedule_t *wanted)
{
    changes_t changes = {.count = reading->task_count};
    for (int i = 0; i < wanted->count; i++) {
        for (int j = 0; j < reading->task_count && !changes.written[i]; j++) {
            const plug_task_t *task = &reading->tasks[j];
            if (task->known && !changes.kept[j] && schedule_task_equal(task->task, wanted->tasks[i])) {
                changes.kept[j] = changes.written[i] = true;
            }
        }
        changes.count += !changes.written[i];
    }
    return changes;
}

static bool add_tasks(const exchange_t *exchange, const schedule_t *wanted, changes_t *changes, bool on)
{
    for (int i = 0; i < wanted->count; i++) {
        if (!changes->written[i] && wanted->tasks[i].on == on) {
            changes->written[i] = true;
            if (!is_linked(exchange, plug_add_task(port_of(exchange), wanted->tasks[i]))) {
                return false;
            }
        }
    }
    return true;
}

// Une tâche étrangère compte comme un allumage : elle part avant l'ajout des nouveaux.
static bool delete_tasks(const exchange_t *exchange, changes_t *changes, bool on)
{
    for (int i = 0; i < exchange->reading.task_count; i++) {
        const plug_task_t *task = &exchange->reading.tasks[i];
        if (!changes->kept[i] && (!task->known || task->task.on) == on) {
            changes->kept[i] = true;
            if (!is_linked(exchange, plug_delete_task(port_of(exchange), task->id))) {
                return false;
            }
        }
    }
    return true;
}

// Dans cet ordre, une extinction ou une durée suit toujours un allumage, même si la liaison coupe entre deux commandes.
static bool send_schedule(exchange_t *exchange, const plan_t *plan)
{
    const schedule_t *wanted = &plan->schedule;
    changes_t changes = find_changes(&exchange->reading, wanted);
    exchange->report.sent = true;
    exchange->report.sent_day = plan->day;
    exchange->report.sent_today = exchange->program.today;
    // Seule une prise remplie par quelqu'un d'autre manque de place.
    if (changes.count > SCHEDULE_TASK_MAX &&
        !(delete_tasks(exchange, &changes, true) && delete_tasks(exchange, &changes, false))) {
        return false;
    }
    return add_tasks(exchange, wanted, &changes, false) && delete_tasks(exchange, &changes, true) &&
           add_tasks(exchange, wanted, &changes, true) && delete_tasks(exchange, &changes, false);
}

// La sortie se juge à l'heure où la prise reçoit l'ordre, pas à celle de la première lecture.
static bool correct_output(exchange_t *exchange, plan_t *plan)
{
    plug_report_t *report = &exchange->reading.report;
    int64_t plug_time = report->time + now_utc(exchange) - exchange->utc;
    plug_answer_t answer = plug_read_output(port_of(exchange), plug_time, report);
    if (answer != PLUG_DONE) {
        return is_linked(exchange, answer);
    }
    set_date(exchange);
    report->time = plug_time;
    plan->output = plan_output(exchange, plan->allowed, plan->trusts_clock);
    if (plan->output.kind == OUTPUT_UNTOUCHED) {
        return true;
    }
    // Noté avant de savoir si l'ordre est reçu : si la réponse se perd, la sortie a pu changer.
    exchange->report.output = plan->output.kind;
    exchange->record.manual_order = plan->output.kind == OUTPUT_MANUAL;
    return is_linked(exchange, plan->output.on ? plug_turn_on(port_of(exchange), plan->output.seconds)
                                               : plug_turn_off(port_of(exchange)));
}

static bool correct(exchange_t *exchange, plan_t *plan)
{
    if ((plan->set_time || plan->send) && has_lost_settings(exchange) && !restore_settings(exchange)) {
        return false;
    }
    return (!plan->set_time || set_time(exchange)) && (!plan->send || send_schedule(exchange, plan)) &&
           correct_output(exchange, plan);
}

// Relire ------------------------------------------------------------------------------------------------

// Juge la relecture comme le fera la fonction de transition, et note ce qui a été fait.
static bool is_confirmed(exchange_t *exchange, const plan_t *plan)
{
    const plug_report_t *report = &exchange->reading.report;
    const output_plan_t *output = &plan->output;
    bool obeyed = output->kind == OUTPUT_UNTOUCHED || report->on == output->on;
    if (!plan->allowed) {
        return obeyed; // Le reste n'a pas été corrigé, exprès.
    }
    plug_record_t record = exchange->record;
    if (exchange->report.sent) {
        program_t program = exchange->request->program;
        program_set_today(&program, exchange->report.sent_today);
        plug_record_sent(&record, &program, exchange->report.sent_day, report->revision);
    }
    record.sending = false;
    unsigned accepted = PLUG_GESTURE | (plan->trusts_clock ? 0 : PLUG_CLOCK_CONFLICT);
    return obeyed && !(plug_check(&exchange->program, &record, exchange->utc, report) & ~accepted);
}

static void note_correction(const exchange_t *exchange, const plan_t *plan, bool confirmed)
{
    const exchange_report_t *report = &exchange->report;
    if (plan->send && report->sent) {
        program_t program = exchange->request->program;
        program_set_today(&program, report->sent_today);
        note(exchange, (journal_event_t){.kind = JOURNAL_SENDING,
                                         .sending = {.program = &program,
                                                     .day = report->sent_day,
                                                     .revision = exchange->reading.report.revision,
                                                     .confirmed = confirmed}});
    }
    const output_plan_t *output = &plan->output;
    if (output->kind != OUTPUT_UNTOUCHED) {
        note(exchange, (journal_event_t){.kind = JOURNAL_ORDER,
                                         .order = {.on = output->on,
                                                   .minutes = (output->seconds + 59) / 60,
                                                   .confirmed = confirmed}});
    }
}

// Une session ------------------------------------------------------------------------------------------

static outcome_t synchronize(exchange_t *exchange)
{
    for (int corrections = 0;; corrections++) {
        plan_t plan = {0};
        compare(exchange);
        if (!make_plan(exchange, &plan)) {
            return EXCHANGE_ASKS_SERVER;
        }
        if (!plan.send && !plan.set_time && plan.output.kind == OUTPUT_UNTOUCHED) {
            return EXCHANGE_OVER;
        }
        if (!exchange->agreed && !exchange->functions->ask_agreement(exchange->request->number)) {
            return EXCHANGE_ABANDONED;
        }
        exchange->agreed = true;
        // Si l'échange reprend au début, il retrouvera une prise à moitié corrigée : c'est un envoi interrompu, pas une
        // prise modifiée par quelqu'un d'autre.
        exchange->record.sending |= plan.allowed;
        if (!correct(exchange, &plan) || !read_plug(exchange)) {
            note_correction(exchange, &plan, false);
            return EXCHANGE_CUT;
        }
        bool confirmed = is_confirmed(exchange, &plan);
        note_correction(exchange, &plan, confirmed);
        if (confirmed || corrections + 1 == CORRECTION_MAX) {
            return EXCHANGE_OVER;
        }
    }
}

static outcome_t run_session(exchange_t *exchange)
{
    const plug_port_t *port = port_of(exchange);
    outcome_t outcome = EXCHANGE_CUT;
    if (port->connect(&exchange->request->address)) {
        bool wifi_is_cut = !exchange->request->cut_wifi || plug_set_wifi(port, false) == PLUG_DONE;
        if (wifi_is_cut && read_plug(exchange)) {
            outcome = synchronize(exchange);
        }
    }
    port->disconnect();
    return outcome;
}

static void finish(exchange_t *exchange)
{
    exchange_report_t *report = &exchange->report;
    report->utc = exchange->utc;
    report->plug = exchange->reading.report;
    report->switched = report->output != OUTPUT_UNTOUCHED && report->plug.on != exchange->first_on;
    exchange->functions->finish(report);
}

static void fail(const exchange_t *exchange, bool server)
{
    exchange->functions->post(
        (action_t){.type = ACTION_EXCHANGE_FAILED,
                   .exchange = {.number = exchange->request->number, .server = server}});
}

void plug_exchange_run(const exchange_request_t *request, const plug_exchange_functions_t *functions)
{
    exchange_t exchange = {
        .request = request,
        .functions = functions,
        .clock = request->clock,
        .program = request->program,
        .accepted = request->accepted,
        .record = request->record,
        .report = {.number = request->number},
    };
    if (request->ask_server || !exchange.clock.known) {
        read_server(&exchange);
    }
    if (!exchange.clock.known) {
        fail(&exchange, true);
        return;
    }
    if (!request->plug) {
        functions->finish(&exchange.report);
        return;
    }
    int64_t start = now_utc(&exchange);
    for (int attempt = 1; !functions->is_abandoned(request->number);) {
        outcome_t outcome = run_session(&exchange);
        if (outcome == EXCHANGE_OVER) {
            finish(&exchange);
            return;
        }
        if (outcome == EXCHANGE_ABANDONED) {
            return;
        }
        if (outcome == EXCHANGE_ASKS_SERVER) {
            read_server(&exchange); // Une seule fois : ensuite, sa réponse est connue.
            continue;
        }
        if (attempt++ == ATTEMPTS) {
            note(&exchange, (journal_event_t){.kind = JOURNAL_UNREACHABLE, .unreachable.since = start});
            fail(&exchange, false);
            return;
        }
        functions->port.wait_ms(RETRY_MS);
    }
}
