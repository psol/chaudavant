// SPDX-License-Identifier: MPL-2.0
#include "plug_commands.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"

#define ZONE "Europe/Paris" // Le même que TIMEZONE_PARIS, avec le nom que demande la prise.
#define MODEL "PlugMG3"
#define VERSION "1."
// Sans heure, l'horloge interne de la prise repart en 2025 : à partir de 2026, une tâche attend qu'on la règle (EXE-07).
#define YEARS "2026-2199"

#define RESPONSE_SIZE 8192 // Vingt tâches prennent 4555 octets.
#define PARAMS_SIZE 320
#define TIMESPEC_SIZE 128

// Un message, et sa réponse. `result` est à libérer avec cJSON_Delete(root).
typedef struct {
    cJSON *root;
    const cJSON *result;
} message_t;

static plug_answer_t ask(const plug_port_t *port, const char *method, const char *params, message_t *message)
{
    static char response[RESPONSE_SIZE]; // Trop grande pour la pile.
    *message = (message_t){0};
    if (!port->call(method, params, response, sizeof(response))) {
        return PLUG_LINK_LOST;
    }
    message->root = cJSON_Parse(response);
    // Sys.SetTime répond « null », ce qui est un résultat.
    message->result = cJSON_GetObjectItemCaseSensitive(message->root, "result");
    return message->result ? PLUG_DONE : PLUG_REFUSED;
}

// Un message dont la réponse n'apprend rien.
static plug_answer_t tell(const plug_port_t *port, const char *method, const char *params)
{
    message_t message;
    plug_answer_t answer = ask(port, method, params, &message);
    cJSON_Delete(message.root);
    return answer;
}

static const cJSON *field(const cJSON *object, const char *name)
{
    return cJSON_GetObjectItemCaseSensitive(object, name);
}

static bool read_number(const cJSON *object, const char *name, double *value)
{
    const cJSON *item = field(object, name);
    if (!cJSON_IsNumber(item)) {
        return false;
    }
    *value = item->valuedouble;
    return true;
}

static const char *read_text(const cJSON *object, const char *name)
{
    const char *text = cJSON_GetStringValue(field(object, name));
    return text ? text : "";
}

// Tâches ------------------------------------------------------------------------------------------------

// Les jours s'écrivent un par un : la prise refuse « 1-12,14-31 ».
static void write_timespec(char text[TIMESPEC_SIZE], schedule_task_t task)
{
    int length = snprintf(text, TIMESPEC_SIZE, "0 %d %d ", task.minute % 60, task.minute / 60);
    const char *comma = "";
    for (int day = 1; day <= 31; day++) {
        if (task.days >> day & 1) {
            length += snprintf(text + length, TIMESPEC_SIZE - length, "%s%d", comma, day);
            comma = ",";
        }
    }
    snprintf(text + length, TIMESPEC_SIZE - length, " * * " YEARS);
}

static uint32_t read_days(const char *text)
{
    uint32_t days = 0;
    char *end;
    for (long day = strtol(text, &end, 10); end != text && day >= 1 && day <= 31; day = strtol(text, &end, 10)) {
        days |= 1u << day;
        if (*end != ',') {
            break;
        }
        text = end + 1;
    }
    return days;
}

// Faux pour une tâche que le contrôleur n'aurait pas écrite ainsi.
static bool read_task(const cJSON *job, schedule_task_t *task)
{
    const char *timespec = read_text(job, "timespec");
    const cJSON *calls = field(job, "calls"), *call = cJSON_GetArrayItem(calls, 0), *params = field(call, "params");
    const cJSON *on = field(params, "on"), *id = field(params, "id");
    int hour, minute, days_at = 0;
    if (!cJSON_IsTrue(field(job, "enable")) || cJSON_GetArraySize(calls) != 1 ||
        strcmp(read_text(call, "method"), "Switch.Set") != 0 || !cJSON_IsNumber(id) || id->valueint != 0 ||
        !cJSON_IsBool(on) || sscanf(timespec, "0 %d %d %n", &minute, &hour, &days_at) < 2 || !days_at || hour < 0 ||
        hour > 23 || minute < 0 || minute > 59) {
        return false;
    }
    double seconds = 0;
    bool has_duration = read_number(params, "toggle_after", &seconds);
    *task = (schedule_task_t){.minute = hour * 60 + minute, .on = cJSON_IsTrue(on), .days = read_days(timespec + days_at)};
    if (has_duration != task->on) {
        return false; // Un allumage a toujours une durée, une extinction jamais.
    }
    if (task->on) {
        if (seconds < 60 || seconds > 2 * DAY_END * 60 || (int)seconds != seconds || (int)seconds % 60) {
            return false;
        }
        task->duration = (int)seconds / 60;
    }
    // Réécrite, elle doit donner le même texte : années, secondes, mois et jours de la semaine compris.
    char expected[TIMESPEC_SIZE];
    write_timespec(expected, *task);
    return strcmp(expected, timespec) == 0;
}

static plug_answer_t read_schedule(const plug_port_t *port, plug_reading_t *reading)
{
    message_t message;
    plug_answer_t answer = ask(port, "Schedule.List", NULL, &message);
    const cJSON *jobs = field(message.result, "jobs"), *job;
    double revision;
    if (answer == PLUG_DONE && (!cJSON_IsArray(jobs) || cJSON_GetArraySize(jobs) > SCHEDULE_TASK_MAX ||
                                !read_number(message.result, "rev", &revision))) {
        answer = PLUG_REFUSED;
    }
    if (answer == PLUG_DONE) {
        plug_report_t *report = &reading->report;
        report->revision = revision;
        cJSON_ArrayForEach(job, jobs)
        {
            plug_task_t *task = &reading->tasks[reading->task_count++];
            double id = 0;
            read_number(job, "id", &id);
            task->id = id;
            task->known = read_task(job, &task->task);
            if (task->known) {
                report->schedule.tasks[report->schedule.count++] = task->task;
            } else {
                report->foreign_tasks = true;
            }
        }
    }
    cJSON_Delete(message.root);
    return answer;
}

plug_answer_t plug_add_task(const plug_port_t *port, schedule_task_t task)
{
    char timespec[TIMESPEC_SIZE], params[PARAMS_SIZE], duration[32] = "";
    write_timespec(timespec, task);
    if (task.on) {
        snprintf(duration, sizeof(duration), ",\"toggle_after\":%d", task.duration * 60);
    }
    snprintf(params, sizeof(params),
             "{\"enable\":true,\"timespec\":\"%s\",\"calls\":[{\"method\":\"Switch.Set\",\"params\":"
             "{\"id\":0,\"on\":%s%s}}]}",
             timespec, task.on ? "true" : "false", duration);
    return tell(port, "Schedule.Create", params);
}

plug_answer_t plug_delete_task(const plug_port_t *port, int id)
{
    char params[32];
    snprintf(params, sizeof(params), "{\"id\":%d}", id);
    return tell(port, "Schedule.Delete", params);
}

// Sortie ------------------------------------------------------------------------------------------------

static plug_source_t read_source(const char *text)
{
    static const struct {
        const char *text;
        plug_source_t source;
    } SOURCES[] = {{"init", PLUG_SOURCE_INIT},
                   {"GATTS", PLUG_SOURCE_BLUETOOTH},
                   {"loopback", PLUG_SOURCE_TASK},
                   {"button", PLUG_SOURCE_BUTTON},
                   {"timer", PLUG_SOURCE_TIMER}};
    for (size_t i = 0; i < sizeof(SOURCES) / sizeof(SOURCES[0]); i++) {
        if (strcmp(text, SOURCES[i].text) == 0) {
            return SOURCES[i].source;
        }
    }
    return PLUG_SOURCE_OTHER;
}

// La prise donne le début et la longueur de la durée en cours, pas ce qui en reste.
typedef struct {
    double started_at, duration;
} plug_timer_t;

static plug_answer_t read_switch(const plug_port_t *port, plug_report_t *report, plug_timer_t *timer)
{
    message_t message;
    plug_answer_t answer = ask(port, "Switch.GetStatus", "{\"id\":0}", &message);
    const cJSON *on = field(message.result, "output");
    if (answer == PLUG_DONE && !cJSON_IsBool(on)) {
        answer = PLUG_REFUSED;
    }
    if (answer == PLUG_DONE) {
        report->on = cJSON_IsTrue(on);
        report->source = read_source(read_text(message.result, "source"));
        *timer = (plug_timer_t){0};
        if (!read_number(message.result, "timer_started_at", &timer->started_at) ||
            !read_number(message.result, "timer_duration", &timer->duration)) {
            timer->duration = 0;
        }
    }
    cJSON_Delete(message.root);
    return answer;
}

// 0 si la durée est illisible, par exemple commencée avant que la prise connaisse l'heure. Le contrôleur la renvoie alors.
static int32_t seconds_left(const plug_report_t *report, plug_timer_t timer, int64_t plug_time)
{
    double left = timer.started_at + timer.duration - plug_time;
    return report->on && timer.duration > 0 && left >= 1 && left <= timer.duration + 1 ? (int32_t)left : 0;
}

plug_answer_t plug_read_output(const plug_port_t *port, int64_t plug_time, plug_report_t *report)
{
    plug_timer_t timer;
    plug_answer_t answer = read_switch(port, report, &timer);
    if (answer == PLUG_DONE) {
        report->seconds_left = seconds_left(report, timer, plug_time);
    }
    return answer;
}

plug_answer_t plug_turn_on(const plug_port_t *port, int seconds)
{
    char params[64];
    snprintf(params, sizeof(params), "{\"id\":0,\"on\":true,\"toggle_after\":%d}", seconds);
    return tell(port, "Switch.Set", params);
}

plug_answer_t plug_turn_off(const plug_port_t *port)
{
    return tell(port, "Switch.Set", "{\"id\":0,\"on\":false}");
}

// Heure et réglages -------------------------------------------------------------------------------------

static plug_answer_t read_time(const plug_port_t *port, plug_reading_t *reading)
{
    message_t message;
    plug_answer_t answer = ask(port, "Sys.GetStatus", NULL, &message);
    if (answer == PLUG_DONE) {
        double time = 0, offset = 0;
        // « null » après une coupure de courant.
        reading->report.has_time = read_number(message.result, "unixtime", &time) && time > 0;
        reading->report.time = time;
        read_number(message.result, "utc_offset", &offset);
        reading->utc_offset = offset;
    }
    cJSON_Delete(message.root);
    return answer;
}

plug_answer_t plug_read(const plug_port_t *port, plug_reading_t *reading)
{
    *reading = (plug_reading_t){0};
    plug_timer_t timer;
    plug_answer_t answer = read_schedule(port, reading);
    if (answer == PLUG_DONE) {
        answer = read_switch(port, &reading->report, &timer);
    }
    // En dernier, pour que l'heure du contrôleur au retour soit celle de la lecture.
    if (answer == PLUG_DONE) {
        answer = read_time(port, reading);
    }
    if (answer == PLUG_DONE) {
        reading->report.seconds_left = seconds_left(&reading->report, timer, reading->report.time);
    }
    return answer;
}

plug_answer_t plug_set_time(const plug_port_t *port)
{
    char params[48];
    int64_t ms = port->now_ms();
    snprintf(params, sizeof(params), "{\"unixtime\":%" PRId64 ".%03d}", ms / 1000, (int)(ms % 1000));
    return tell(port, "Sys.SetTime", params);
}

plug_answer_t plug_set_zone(const plug_port_t *port)
{
    return tell(port, "Sys.SetConfig", "{\"config\":{\"location\":{\"tz\":\"" ZONE "\"}}}");
}

plug_answer_t plug_set_wifi(const plug_port_t *port, bool enabled)
{
    // La prise peut aussi rejoindre deux réseaux. Le contrôleur ne les active jamais, mais les coupe.
    plug_answer_t answer = tell(port, "WiFi.SetConfig",
                                enabled ? "{\"config\":{\"ap\":{\"enable\":true}}}"
                                        : "{\"config\":{\"ap\":{\"enable\":false},\"sta\":{\"enable\":false},"
                                          "\"sta1\":{\"enable\":false}}}");
    if (answer != PLUG_DONE) {
        return answer;
    }
    message_t message;
    answer = ask(port, "WiFi.GetConfig", NULL, &message);
    if (answer == PLUG_DONE) {
        bool point = cJSON_IsTrue(field(field(message.result, "ap"), "enable"));
        bool joins = cJSON_IsTrue(field(field(message.result, "sta"), "enable")) ||
                     cJSON_IsTrue(field(field(message.result, "sta1"), "enable"));
        answer = (enabled ? point : !point && !joins) ? PLUG_DONE : PLUG_REFUSED;
    }
    cJSON_Delete(message.root);
    return answer;
}

plug_answer_t plug_read_model(const plug_port_t *port, bool *supported)
{
    message_t message;
    plug_answer_t answer = ask(port, "Shelly.GetDeviceInfo", NULL, &message);
    *supported = strcmp(read_text(message.result, "app"), MODEL) == 0 &&
                 strncmp(read_text(message.result, "ver"), VERSION, strlen(VERSION)) == 0;
    cJSON_Delete(message.root);
    return answer;
}
