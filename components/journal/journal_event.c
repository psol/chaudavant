// SPDX-License-Identifier: MPL-2.0
#include "journal_event.h"

#include <inttypes.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "local_time.h"

// Point-virgule et virgule décimale : un tableur réglé en français ouvre le fichier sans rien demander.
// Les trois octets du début lui disent que le texte est en UTF-8.
const char JOURNAL_HEADER[] =
    "\xEF\xBB\xBF"
    "Date;Heure;Décalage UTC;Événement;Incident;Température (°C);Batterie (%);Suite;Causes;Heure de la prise;"
    "Écart (s);Journée attendue;Programmation attendue;Programmation lue;Compteur attendu;Compteur lu;"
    "Sortie attendue;Sortie lue;Origine du dernier ordre;Envoi commencé;Journée du dernier envoi;"
    "Programmation du dernier envoi;Dernier envoi utile jusqu'à;Dernière commande manuelle;"
    "Éteinte à la main jusqu'à;Détail\n";

static const char *const KINDS[] = {
    [JOURNAL_WAKE_UP] = "Réveil périodique",
    [JOURNAL_SYNC] = "Synchronisation",
    [JOURNAL_UNREACHABLE] = "Prise inaccessible",
    [JOURNAL_SENDING] = "Envoi",
    [JOURNAL_ORDER] = "Ordre à la prise",
    [JOURNAL_CLOCK] = "Horloge corrigée",
    [JOURNAL_RESTART] = "Redémarrage après une erreur",
    [JOURNAL_ERROR] = "Erreur",
};

#define INCIDENT "oui"
#define INCIDENT_COLUMN 4 // Nombre de colonnes avant « Incident ».

static const char *const RESTARTS[] = {
    [RESTART_CRASH] = "plantage",
    [RESTART_WATCHDOG] = "firmware bloqué",
    [RESTART_LOW_VOLTAGE] = "tension trop basse",
};

static const char *const RESULTS[] = {
    [PLUG_IN_SYNC] = "conforme",
    [PLUG_ACCEPTED] = "acceptée",
    [PLUG_TO_CORRECT] = "à corriger",
    [PLUG_UNEXPLAINED] = "problème signalé",
};

static const char *const SOURCES[] = {
    [PLUG_SOURCE_INIT] = "aucun depuis le démarrage",
    [PLUG_SOURCE_BLUETOOTH] = "contrôleur",
    [PLUG_SOURCE_TASK] = "tâche",
    [PLUG_SOURCE_BUTTON] = "bouton",
    [PLUG_SOURCE_TIMER] = "fin d'une durée",
    [PLUG_SOURCE_OTHER] = "autre",
};

static const struct {
    unsigned cause;
    const char *text;
} CAUSES[] = {
    {PLUG_OUTDATED, "journée ou programme changé"},
    {PLUG_GESTURE, "geste de l'utilisateur"},
    {PLUG_SEND_INTERRUPTED, "envoi interrompu"},
    {PLUG_LATE, "envoi en retard"},
    {PLUG_POWER_CUT, "coupure de courant"},
    {PLUG_CLOCK_CONFLICT, "conflit d'heure"},
    {PLUG_SUMMER_TIME, "plages manquées à l'heure d'été"},
    {PLUG_SCHEDULE_CHANGED, "programmation inconnue, compteur changé"},
    {PLUG_SCHEDULE_MISTAKEN, "programmation inconnue, compteur inchangé"},
    {PLUG_STATE_UNKNOWN, "sortie contraire sans cause connue"},
};

typedef struct {
    char *text;
    size_t length;
} line_t;

// Garde toujours la place de la fin de ligne.
__attribute__((format(printf, 2, 3))) static void add(line_t *line, const char *format, ...)
{
    size_t room = JOURNAL_LINE_SIZE - 1 - line->length;
    va_list args;
    va_start(args, format);
    int length = vsnprintf(line->text + line->length, room, format, args);
    va_end(args);
    if (length > 0) {
        line->length += (size_t)length < room ? (size_t)length : room - 1;
    }
}

static void next_cell(line_t *line)
{
    add(line, ";");
}

static void skip_cells(line_t *line, int count)
{
    for (int i = 0; i < count; i++) {
        next_cell(line);
    }
}

static void add_date(line_t *line, int32_t date)
{
    // Calcul civil de la bibliothèque C, sans fuseau : la date est déjà locale.
    time_t seconds = (time_t)date * DAY_END * 60;
    struct tm day;
    gmtime_r(&seconds, &day);
    add(line, "%04d-%02d-%02d", day.tm_year + 1900, day.tm_mon + 1, day.tm_mday);
}

static void add_clock(line_t *line, int second)
{
    add(line, "%02d:%02d:%02d", second / 3600, second / 60 % 60, second % 60);
}

static void add_instant(line_t *line, int64_t utc)
{
    local_time_t local = local_from_utc(utc);
    add_date(line, local.date);
    add(line, " ");
    add_clock(line, local.second);
}

static void add_days(line_t *line, uint32_t days)
{
    int missing = 0;
    for (int day = 1; day <= 31; day++) {
        missing += !(days >> day & 1);
    }
    if (!missing) {
        return;
    }
    // La plupart des tâches excluent un ou deux jours : on nomme alors ceux-là.
    bool exclude = missing <= 15;
    add(line, exclude ? " sauf le" : " le");
    for (int day = 1; day <= 31; day++) {
        if ((days >> day & 1) != exclude) {
            add(line, " %d", day);
        }
    }
}

static void add_schedule(line_t *line, const schedule_t *schedule)
{
    if (!schedule->count) {
        add(line, "aucune tâche");
    }
    for (int i = 0; i < schedule->count; i++) {
        const schedule_task_t *task = &schedule->tasks[i];
        add(line, "%s%d:%02d ", i ? ", " : "", task->minute / 60, task->minute % 60);
        if (task->on) {
            add(line, "allumer %d min", task->duration);
        } else {
            add(line, "éteindre");
        }
        add_days(line, task->days);
    }
}

// Presque toujours, les trois programmations sont les mêmes. On ne l'écrit qu'une fois.
static void add_compared_schedule(line_t *line, const schedule_t *schedule, const schedule_t *expected)
{
    if (schedule_equal(schedule, expected)) {
        add(line, "comme attendu");
    } else {
        add_schedule(line, schedule);
    }
}

static void add_output(line_t *line, bool on)
{
    add(line, on ? "allumée" : "éteinte");
}

static void add_confirmation(line_t *line, bool confirmed)
{
    add(line, confirmed ? "confirmé" : "échec");
}

// De « Suite » à « Éteinte à la main jusqu'à ».
static void add_sync(line_t *line, const journal_event_t *event)
{
    const program_t *program = event->sync.program;
    const plug_record_t *record = event->sync.record;
    const plug_report_t *report = event->sync.report;
    int second = local_from_utc(event->utc).second;
    int day = day_to_send(program, second / 60);
    schedule_t expected = schedule_for_day(program, day);
    day_union_t today = day_union(program, 0);

    add(line, "%s", RESULTS[plug_result(event->sync.causes)]);
    next_cell(line);
    const char *separator = "";
    for (size_t i = 0; i < sizeof CAUSES / sizeof CAUSES[0]; i++) {
        if (event->sync.causes & CAUSES[i].cause) {
            add(line, "%s%s", separator, CAUSES[i].text);
            separator = " + ";
        }
    }
    next_cell(line);
    if (report->has_time) {
        add_instant(line, report->time);
        next_cell(line);
        add(line, "%" PRId64, report->time - event->utc);
    } else {
        add(line, "inconnue");
        next_cell(line);
    }
    next_cell(line);
    add_date(line, program->today + day);
    next_cell(line);
    add_schedule(line, &expected);
    next_cell(line);
    if (report->foreign_tasks) {
        add_schedule(line, &report->schedule);
        add(line, ", et des tâches que le contrôleur n'écrit pas");
    } else {
        add_compared_schedule(line, &report->schedule, &expected);
    }
    next_cell(line);
    if (record->confirmed) {
        add(line, "%" PRId32, record->revision);
    }
    next_cell(line);
    add(line, "%" PRId32, report->revision);
    next_cell(line);
    add_output(line, union_is_on(&today, second));
    next_cell(line);
    add_output(line, report->on);
    next_cell(line);
    add(line, "%s", SOURCES[report->source]);
    next_cell(line);
    add(line, record->sending ? "oui" : "non");
    next_cell(line);
    if (record->confirmed) {
        add_date(line, record->date);
        next_cell(line);
        add_compared_schedule(line, &record->schedule, &expected);
        next_cell(line);
        add_instant(line, record->useful_until);
    } else {
        add(line, "aucun");
        skip_cells(line, 2);
    }
    next_cell(line);
    add(line, record->manual_order ? "oui" : "non");
    next_cell(line);
    if (record->off_until) {
        add_instant(line, record->off_until);
    }
    next_cell(line);
}

static void add_sending(line_t *line, const journal_event_t *event)
{
    const program_t *program = event->sending.program;
    schedule_t schedule = schedule_for_day(program, event->sending.day);
    add_confirmation(line, event->sending.confirmed);
    skip_cells(line, 4);
    add_date(line, program->today + event->sending.day);
    next_cell(line);
    add_schedule(line, &schedule);
    skip_cells(line, 3);
    if (event->sending.confirmed) {
        add(line, "%" PRId32, event->sending.revision);
    }
    skip_cells(line, 10);
}

static void add_order(line_t *line, const journal_event_t *event)
{
    add_confirmation(line, event->order.confirmed);
    skip_cells(line, 9);
    add_output(line, event->order.on);
    skip_cells(line, 9);
    if (event->order.on) {
        add(line, "pendant %d min", event->order.minutes);
    }
}

static void add_clock_shift(line_t *line, const journal_event_t *event)
{
    skip_cells(line, 18);
    add(line, "horloge %s, d'après le %s, ", event->clock.plug ? "de la prise" : "du contrôleur",
        event->clock.from_server ? "serveur de temps" : "contrôleur");
    if (event->clock.had_time) {
        add(line, "décalée de %+" PRId64 " s", event->clock.shift);
    } else {
        add(line, "qui n'avait plus d'heure");
    }
}

bool event_is_incident(const journal_event_t *event)
{
    switch (event->kind) {
    case JOURNAL_SYNC:
        return plug_is_incident(event->sync.causes);
    case JOURNAL_UNREACHABLE:
    case JOURNAL_RESTART:
        return true;
    default:
        return false;
    }
}

bool journal_line_is_incident(const char *line)
{
    for (int i = 0; line && i < INCIDENT_COLUMN; i++) {
        line = strchr(line, ';');
        line = line ? line + 1 : NULL;
    }
    return line && !strncmp(line, INCIDENT ";", sizeof INCIDENT);
}

size_t journal_line(const journal_event_t *event, char text[JOURNAL_LINE_SIZE])
{
    line_t line = {.text = text};
    local_time_t local = local_from_utc(event->utc);
    int offset = (int)((int64_t)local.date * DAY_END + local.second / 60 - event->utc / 60);

    add_date(&line, local.date);
    next_cell(&line);
    add_clock(&line, local.second);
    next_cell(&line);
    add(&line, "%c%02d:%02d", offset < 0 ? '-' : '+', (offset < 0 ? -offset : offset) / 60,
        (offset < 0 ? -offset : offset) % 60);
    next_cell(&line);
    add(&line, "%s", KINDS[event->kind]);
    next_cell(&line);
    if (event_is_incident(event)) {
        add(&line, INCIDENT);
    }
    next_cell(&line);
    if (event->temperature != JOURNAL_TEMPERATURE_UNKNOWN) {
        int tenths = event->temperature < 0 ? -event->temperature : event->temperature;
        add(&line, "%s%d,%d", event->temperature < 0 ? "-" : "", tenths / 10, tenths % 10);
    }
    next_cell(&line);
    if (event->battery != JOURNAL_BATTERY_UNKNOWN) {
        add(&line, "%d", event->battery);
    }
    next_cell(&line);

    switch (event->kind) {
    case JOURNAL_WAKE_UP:
        skip_cells(&line, 18);
        break;
    case JOURNAL_SYNC:
        add_sync(&line, event);
        break;
    case JOURNAL_UNREACHABLE:
        skip_cells(&line, 18);
        add(&line, "depuis ");
        add_instant(&line, event->unreachable.since);
        break;
    case JOURNAL_SENDING:
        add_sending(&line, event);
        break;
    case JOURNAL_ORDER:
        add_order(&line, event);
        break;
    case JOURNAL_CLOCK:
        add_clock_shift(&line, event);
        break;
    case JOURNAL_RESTART:
        skip_cells(&line, 18);
        add(&line, "%s", RESTARTS[event->restart]);
        break;
    case JOURNAL_ERROR:
        skip_cells(&line, 18);
        // Ces caractères décaleraient les colonnes.
        for (const char *c = event->error; *c; c++) {
            add(&line, "%c", strchr(";\"\r\n", *c) ? ' ' : *c);
        }
        break;
    }
    text[line.length++] = '\n';
    text[line.length] = '\0';
    return line.length;
}
