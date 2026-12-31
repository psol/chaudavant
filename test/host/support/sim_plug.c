// SPDX-License-Identifier: MPL-2.0
//
// Chaque règle vient d'un constat de specs/hardware.md, ou porte la mention « supposé ». Un écart avec la
// vraie prise se corrige ici et dans hardware.md.
#include "sim_plug.h"

#include <ctype.h>
#include <inttypes.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "cJSON.h"
#include "unity.h"

#define NAME "shellyplugmg3-000000000000"
// Sans heure, l'horloge interne repart de la date de fabrication du firmware : 20251209-070625, en UTC.
#define FIRMWARE_ID "20251209-070625/geeb7eab"
#define FIRMWARE_S INT64_C(1765263985)
#define DAY_US 86400e6

// Codes d'erreur de la documentation de Shelly.
#define INVALID_ARGUMENT -103
#define NOT_FOUND -105
#define RESOURCE_EXHAUSTED -108
#define NO_HANDLER 404

#define BAD_TIMESPEC "Invalid argument 'timespec': Failed validation!"

// Horloge de la prise -------------------------------------------------------------------------

static int64_t plug_ms_at(const sim_plug_t *plug, int64_t us)
{
    int64_t elapsed = us - plug->anchor_us;
    return plug->anchor_ms + (int64_t)floor(elapsed / 1000.0 + elapsed * plug->drift_ms_per_day / DAY_US);
}

// Premier instant du test où la prise marque au moins `ms`.
static int64_t us_when(const sim_plug_t *plug, int64_t ms)
{
    double rate = 1 + plug->drift_ms_per_day / 86400e3;
    int64_t us = plug->anchor_us + (int64_t)((ms - plug->anchor_ms) * 1000 / rate) - 2;
    while (plug_ms_at(plug, us) < ms) {
        us++;
    }
    return us;
}

static void set_clock(sim_plug_t *plug, int64_t ms)
{
    plug->anchor_us = plug->clock->us;
    plug->anchor_ms = plug->set_ms = ms;
    // Une tâche sautée n'est pas rattrapée. Une tâche prévue à cette milliseconde s'exécute (supposé).
    plug->checked_s = (ms + 999) / 1000 - 1;
}

static int offset_s(const sim_plug_t *plug, int64_t unix_s)
{
    return plug->paris ? sim_paris_offset_s(unix_s) : 0;
}

// Sortie -------------------------------------------------------------------------------------

static void set_output(sim_plug_t *plug, int64_t at_us, bool on, const char *source)
{
    snprintf(plug->source, sizeof(plug->source), "%s", source);
    if (plug->on == on) {
        return;
    }
    plug->on = on;
    TEST_ASSERT_TRUE_MESSAGE(plug->change_count < SIM_PLUG_CHANGES,
                             "Trop de changements : appeler sim_plug_clear_changes()");
    sim_plug_change_t *change = &plug->changes[plug->change_count++];
    change->at_ms = plug->clock->start_ms + at_us / 1000;
    change->on = on;
    memcpy(change->source, plug->source, sizeof(change->source));
}

// Tout nouvel ordre annule la durée en cours, quelle que soit son origine.
static void command(sim_plug_t *plug, int64_t at_us, bool on, double toggle_after, const char *tag,
                    const char *source)
{
    plug->timer_end_us = 0;
    plug->timer_s = 0;
    snprintf(plug->tag, sizeof(plug->tag), "%s", tag ? tag : "");
    set_output(plug, at_us, on, source);
    if (toggle_after > 0) {
        plug->timer_s = toggle_after;
        plug->timer_started_s = plug->time_known ? plug_ms_at(plug, at_us) / 1000 : 0;
        plug->timer_end_us = at_us + (int64_t)(toggle_after * 1e6);
    }
}

// Démarrage : l'heure et la durée en cours sont perdues, la sortie est éteinte. Les tâches, le fuseau et
// les réglages du WiFi sont conservés.
static void boot(sim_plug_t *plug, int64_t at_us)
{
    plug->linked = false;
    plug->timer_end_us = plug->reboot_us = 0;
    plug->timer_s = 0;
    plug->tag[0] = '\0';
    set_output(plug, at_us, false, "init");
    plug->time_known = false;
    plug->boot_us = plug->anchor_us = at_us;
    plug->anchor_ms = plug->set_ms = FIRMWARE_S * 1000;
    plug->checked_s = FIRMWARE_S - 1;
}

// Ordres de sortie, communs aux messages et aux tâches ---------------------------------------------

typedef struct {
    int code;
    char text[160];
} rpc_error_t;

static bool refuse(rpc_error_t *error, int code, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    error->code = code;
    vsnprintf(error->text, sizeof(error->text), format, arguments);
    va_end(arguments);
    return false;
}

static bool not_simulated(rpc_error_t *error, int code, const char *what)
{
    fprintf(stderr, "Prise simulée : « %s » n'est pas simulé\n", what);
    return refuse(error, code, "%s", what);
}

static bool find_id(const cJSON *params, int *id, rpc_error_t *error)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(params, "id");
    if (!cJSON_IsNumber(item)) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'id'!");
    }
    *id = item->valueint;
    return true;
}

static bool find_switch(const cJSON *params, rpc_error_t *error)
{
    int id;
    return find_id(params, &id, error) &&
           (id == 0 || refuse(error, NOT_FOUND, "Argument 'id', value %d not found!", id));
}

// Avec apply à false, vérifie seulement.
static bool run_switch(sim_plug_t *plug, const char *method, const cJSON *params, int64_t at_us,
                       const char *source, bool apply, rpc_error_t *error)
{
    bool toggles = strcmp(method, "Switch.Toggle") == 0;
    if (!toggles && strcmp(method, "Switch.Set") != 0) {
        return not_simulated(error, NO_HANDLER, method);
    }
    if (!find_switch(params, error)) {
        return false;
    }
    const cJSON *on = cJSON_GetObjectItemCaseSensitive(params, "on");
    const cJSON *after = cJSON_GetObjectItemCaseSensitive(params, "toggle_after");
    const cJSON *tag = cJSON_GetObjectItemCaseSensitive(params, "tag");
    if (!toggles && !cJSON_IsBool(on)) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'on'!");
    }
    if (after && !cJSON_IsNumber(after)) {
        return refuse(error, INVALID_ARGUMENT, "Argument 'toggle_after' must be a number!");
    }
    if (apply) {
        command(plug, at_us, toggles ? !plug->on : cJSON_IsTrue(on), after && !toggles ? after->valuedouble : 0,
                cJSON_GetStringValue(tag), source);
    }
    return true;
}

// Mémoire de la prise (KVS) ---------------------------------------------------------------------

static sim_plug_value_t *find_value(sim_plug_t *plug, const char *key)
{
    for (int i = 0; i < SIM_PLUG_KEYS; i++) {
        if (strcmp(plug->values[i].key, key) == 0) {
            return &plug->values[i];
        }
    }
    return NULL;
}

static bool find_key(const cJSON *params, const char **key, rpc_error_t *error)
{
    *key = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "key"));
    if (!*key || !**key || strlen(*key) >= SIM_PLUG_KEY_SIZE) {
        return refuse(error, INVALID_ARGUMENT, "Missing or bad argument 'key'!");
    }
    return true;
}

// Avec apply à false, vérifie seulement.
static bool set_value(sim_plug_t *plug, const cJSON *params, bool apply, rpc_error_t *error)
{
    const char *key;
    const cJSON *value = cJSON_GetObjectItemCaseSensitive(params, "value");
    char text[SIM_PLUG_VALUE_SIZE];
    if (!find_key(params, &key, error)) {
        return false;
    }
    if (!value || !cJSON_PrintPreallocated((cJSON *)value, text, sizeof(text), false)) {
        return refuse(error, INVALID_ARGUMENT, "Missing or bad argument 'value'!");
    }
    if (apply) {
        sim_plug_value_t *slot = find_value(plug, key);
        slot = slot ? slot : find_value(plug, "");
        if (!slot) {
            return refuse(error, RESOURCE_EXHAUSTED, "Too many keys!");
        }
        snprintf(slot->key, sizeof(slot->key), "%s", key);
        memcpy(slot->value, text, sizeof(text));
        plug->kvs_rev++;
    }
    return true;
}

// Tâches --------------------------------------------------------------------------------------

// Les ordres qu'une tâche peut donner. Avec apply à false, vérifie seulement.
static bool run_job_call(sim_plug_t *plug, const char *method, const cJSON *params, int64_t at_us, bool apply,
                         rpc_error_t *error)
{
    return strcmp(method, "KVS.Set") == 0 ? set_value(plug, params, apply, error)
                                          : run_switch(plug, method, params, at_us, "loopback", apply, error);
}

static bool read_value(const char **text, const char *const *names, int name_count, int first_name, int *value)
{
    if (isdigit((unsigned char)**text)) {
        char *end;
        *value = strtol(*text, &end, 10);
        *text = end;
        return true;
    }
    for (int i = 0; i < name_count; i++) {
        if (strncasecmp(*text, names[i], 3) == 0) {
            *text += 3;
            *value = first_name + i;
            return true;
        }
    }
    return false;
}

// Lit un champ, comme « * », « 5 », « 1,3 », « 1-5 », « 1,3-5 » ou « */15 ». Rend un bit par valeur. Comme la
// vraie prise, refuse une virgule après un intervalle, comme « 1-14,16-31 », alors que la documentation le permet.
// La vraie prise accepte « 1,3-5 » : son exécution ces jours-là est supposée.
static bool read_field(const char *text, int low, int high, const char *const *names, int name_count,
                       uint64_t *bits)
{
    *bits = 0;
    while (true) {
        int first = low, last = high, step = 1;
        bool is_range = false;
        if (*text == '*' || *text == '?') {
            text++;
        } else {
            if (!read_value(&text, names, name_count, low, &first)) {
                return false;
            }
            last = first;
            if (*text == '-') {
                is_range = true;
                text++;
                if (!read_value(&text, names, name_count, low, &last)) {
                    return false;
                }
            } else if (*text == '/') {
                last = high;
            }
        }
        if (*text == '/') {
            text++;
            if (!read_value(&text, NULL, 0, 0, &step)) {
                return false;
            }
        }
        if (first < low || last > high || first > last || step < 1) {
            return false;
        }
        for (int value = first; value <= last; value += step) {
            *bits |= UINT64_C(1) << value;
        }
        if (*text == '\0') {
            return true;
        }
        if (*text++ != ',' || is_range) {
            return false;
        }
    }
}

// Lit « * », « 2026 » ou « 2026-2199 ». Les autres écritures ne sont pas essayées sur la vraie prise.
static bool read_years(const char *text, sim_plug_job_t *job)
{
    job->first_year = 1970;
    job->last_year = 2199;
    if (strcmp(text, "*") == 0) {
        return true;
    }
    if (!read_value(&text, NULL, 0, 0, &job->first_year)) {
        return false;
    }
    job->last_year = job->first_year;
    if (*text == '-') {
        text++;
        if (!read_value(&text, NULL, 0, 0, &job->last_year)) {
            return false;
        }
    }
    return *text == '\0' && job->first_year >= 1970 && job->last_year <= 2199 && job->first_year <= job->last_year;
}

static bool read_timespec(const char *text, sim_plug_job_t *job, rpc_error_t *error)
{
    static const char *const MONTHS[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                         "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    static const char *const DAYS[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const struct {
        int low, high;
        const char *const *names;
        int name_count;
    } FIELDS[] = {{0, 59, NULL, 0}, {0, 59, NULL, 0},    {0, 23, NULL, 0},
                  {1, 31, NULL, 0}, {1, 12, MONTHS, 12}, {0, 7, DAYS, 7}};
    if (*text == '@') {
        return not_simulated(error, INVALID_ARGUMENT, text);
    }
    char copy[SIM_PLUG_TIMESPEC_SIZE], *fields[8], *rest = NULL;
    if (strlen(text) >= sizeof(copy)) {
        return refuse(error, INVALID_ARGUMENT, BAD_TIMESPEC);
    }
    strcpy(copy, text);
    int count = 0;
    for (char *field = strtok_r(copy, " ", &rest); field && count < 8; field = strtok_r(NULL, " ", &rest)) {
        fields[count++] = field;
    }
    if (count < 5 || count > 7) {
        return refuse(error, INVALID_ARGUMENT, BAD_TIMESPEC);
    }
    if (count == 7 && strpbrk(fields[6], ",/")) {
        return not_simulated(error, INVALID_ARGUMENT, text);
    }
    if (!read_years(count == 7 ? fields[6] : "*", job)) {
        return refuse(error, INVALID_ARGUMENT, BAD_TIMESPEC);
    }
    count = count == 7 ? 6 : count;
    // Avec cinq champs, les secondes manquent : elles valent 0.
    uint64_t bits[6] = {1};
    for (int i = 6 - count; i < 6; i++) {
        if (!read_field(fields[i - 6 + count], FIELDS[i].low, FIELDS[i].high, FIELDS[i].names,
                        FIELDS[i].name_count, &bits[i])) {
            return refuse(error, INVALID_ARGUMENT, BAD_TIMESPEC);
        }
    }
    job->seconds = bits[0];
    job->minutes = bits[1];
    job->hours = bits[2];
    job->days = bits[3];
    job->months = bits[4];
    job->weekdays = (bits[5] | bits[5] >> 7) & 0x7f;  // 0 et 7 sont le dimanche.
    if (job->days != 0xfffffffeu && job->weekdays != 0x7f) {
        // L'effet d'un jour du mois et d'un jour de la semaine ensemble n'est pas documenté.
        return not_simulated(error, INVALID_ARGUMENT, text);
    }
    strcpy(job->timespec, text);
    return true;
}

static bool has_bit(uint64_t bits, int bit)
{
    return bits >> bit & 1;
}

static bool matches(const sim_plug_job_t *job, sim_date_t date)
{
    return has_bit(job->seconds, date.second) && has_bit(job->minutes, date.minute) &&
           has_bit(job->hours, date.hour) && has_bit(job->days, date.day) && has_bit(job->months, date.month) &&
           has_bit(job->weekdays, date.weekday) && date.year >= job->first_year && date.year <= job->last_year;
}

// Défaut de la prise : si elle passe seule à l'heure d'été, elle manque ses tâches jusqu'à sa remise à
// l'heure. Une tâche prévue entre 2:00 et 3:00, une heure qui n'existe pas, s'exécute une heure plus tard.
// Essayé jusqu'à 5:08. Supposé : elle manque le reste de la journée, puis reprend le lendemain.
static bool job_is_due(const sim_plug_t *plug, const sim_plug_job_t *job, int64_t unix_s)
{
    sim_date_t date = sim_date(unix_s, offset_s(plug, unix_s));
    if (plug->paris) {
        int64_t change = sim_paris_summer_start_s(date.year);
        bool same_day = date.month == 3 && date.day == sim_date(change, 7200).day;
        if (same_day && unix_s >= change && plug->set_ms < change * 1000) {
            date = sim_date(unix_s, 3600);
            return date.hour == 2 && matches(job, date);
        }
    }
    // Supposé : au passage à l'heure d'hiver, une tâche prévue entre 2:00 et 3:00 s'exécute deux fois.
    return matches(job, date);
}

static void run_calls(sim_plug_t *plug, const sim_plug_job_t *job, int64_t at_us)
{
    cJSON *calls = cJSON_Parse(job->calls);
    const cJSON *item;
    cJSON_ArrayForEach(item, calls)
    {
        rpc_error_t ignored;
        run_job_call(plug, cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "method")),
                     cJSON_GetObjectItemCaseSensitive(item, "params"), at_us, true, &ignored);
    }
    cJSON_Delete(calls);
}

// Prochaine seconde, après checked_s et jusqu'à `last`, où une tâche peut s'exécuter. Le décalage des
// fuseaux connus est un nombre entier d'heures : les minutes sont celles d'UTC.
static bool next_second(const sim_plug_t *plug, int64_t last, int64_t *found)
{
    uint64_t seconds = 0, minutes = 0;
    for (int i = 0; i < SIM_PLUG_JOBS; i++) {
        if (plug->jobs[i].id && plug->jobs[i].enable) {
            seconds |= plug->jobs[i].seconds;
            minutes |= plug->jobs[i].minutes;
        }
    }
    if (!minutes) {
        return false;
    }
    for (int64_t s = plug->checked_s + 1; s <= last;) {
        if (!has_bit(minutes, s / 60 % 60)) {
            s += 60 - s % 60;
        } else if (!has_bit(seconds, s % 60)) {
            s++;
        } else {
            *found = s;
            return true;
        }
    }
    return false;
}

// Fait vivre la prise jusqu'à l'heure du test. Chaque fonction publique commence par là.
static void catch_up(sim_plug_t *plug)
{
    int64_t now = plug->clock->us;
    while (plug->powered) {
        int64_t second = 0, job_us = INT64_MAX;
        if (next_second(plug, plug_ms_at(plug, now) / 1000, &second)) {
            job_us = us_when(plug, second * 1000);
        }
        int64_t timer_us = plug->timer_end_us ? plug->timer_end_us : INT64_MAX;
        int64_t reboot_us = plug->reboot_us ? plug->reboot_us : INT64_MAX;
        if (reboot_us <= now && reboot_us <= timer_us && reboot_us <= job_us) {
            boot(plug, reboot_us);
        } else if (timer_us <= now && timer_us <= job_us) {
            command(plug, timer_us, !plug->on, 0, NULL, "timer");
        } else if (job_us <= now) {
            plug->checked_s = second;
            for (int i = 0; i < SIM_PLUG_JOBS; i++) {
                const sim_plug_job_t *job = &plug->jobs[i];
                if (job->id && job->enable && job_is_due(plug, job, second)) {
                    run_calls(plug, job, job_us);
                }
            }
        } else {
            // Le temps passé sans tâche est vu aussi : une tâche ajoutée plus tard ne le rattrape pas.
            int64_t reached = plug_ms_at(plug, now) / 1000;
            plug->checked_s = reached > plug->checked_s ? reached : plug->checked_s;
            break;
        }
    }
}

static sim_plug_job_t *find_job(sim_plug_t *plug, int id)
{
    for (int i = 0; i < SIM_PLUG_JOBS; i++) {
        if (plug->jobs[i].id == id) {
            return &plug->jobs[i];
        }
    }
    return NULL;
}

// Remplit une tâche. Un champ absent garde sa valeur, sauf pour une nouvelle tâche.
static bool read_job(sim_plug_t *plug, const cJSON *params, sim_plug_job_t *job, bool is_new, rpc_error_t *error)
{
    const cJSON *enable = cJSON_GetObjectItemCaseSensitive(params, "enable");
    const char *timespec = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "timespec"));
    const cJSON *calls = cJSON_GetObjectItemCaseSensitive(params, "calls");
    if (is_new && !timespec) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'timespec'!");
    }
    if (is_new && !calls) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'calls'!");
    }
    if (enable && !cJSON_IsBool(enable)) {
        return refuse(error, INVALID_ARGUMENT, "Argument 'enable' must be a boolean!");
    }
    job->enable = enable ? cJSON_IsTrue(enable) : is_new || job->enable;
    if (timespec && !read_timespec(timespec, job, error)) {
        return false;
    }
    if (!calls) {
        return true;
    }
    int count = cJSON_GetArraySize(calls);
    if (!cJSON_IsArray(calls) || count < 1 || count > 5) {
        return refuse(error, INVALID_ARGUMENT, "Argument 'calls' is invalid!");
    }
    const cJSON *item;
    cJSON_ArrayForEach(item, calls)
    {
        const char *method = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(item, "method"));
        if (!method) {
            return refuse(error, INVALID_ARGUMENT, "Missing required argument 'method'!");
        }
        if (!run_job_call(plug, method, cJSON_GetObjectItemCaseSensitive(item, "params"), 0, false, error)) {
            return false;
        }
    }
    return cJSON_PrintPreallocated((cJSON *)calls, job->calls, sizeof(job->calls), false) ||
           not_simulated(error, INVALID_ARGUMENT, "tâche trop longue");
}

// Messages ------------------------------------------------------------------------------------

typedef struct {
    char *text;
    size_t size, length;
} writer_t;

__attribute__((format(printf, 2, 3))) static void add(writer_t *writer, const char *format, ...)
{
    size_t room = writer->length < writer->size ? writer->size - writer->length : 0;
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(room ? writer->text + writer->length : NULL, room, format, arguments);
    va_end(arguments);
    writer->length += length;
}

typedef bool (*method_t)(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error);

static bool switch_order(sim_plug_t *plug, const char *method, const cJSON *params, writer_t *out,
                         rpc_error_t *error)
{
    bool was_on = plug->on;
    if (!run_switch(plug, method, params, plug->clock->us, "GATTS", true, error)) {
        return false;
    }
    add(out, "{\"was_on\":%s}", was_on ? "true" : "false");
    return true;
}

static bool switch_set(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    return switch_order(plug, "Switch.Set", params, out, error);
}

static bool switch_toggle(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    return switch_order(plug, "Switch.Toggle", params, out, error);
}

static bool switch_get_status(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    if (!find_switch(params, error)) {
        return false;
    }
    double watts = plug->on ? plug->load_watts : 0;
    add(out, "{\"id\":0,\"source\":\"%s\",\"tag\":", plug->source);
    add(out, plug->tag[0] ? "\"%s\"" : "null%s", plug->tag);
    add(out, ", \"output\":%s", plug->on ? "true" : "false");
    if (plug->timer_end_us) {
        add(out, ", \"timer_started_at\":%" PRId64 ", \"timer_duration\":%.2f", plug->timer_started_s,
            plug->timer_s);
    }
    add(out, ", \"apower\":%.1f, \"voltage\":233.7, \"freq\":50.0, \"current\":%.3f, \"aenergy\":{\"total\":0.000}"
             ", \"ret_aenergy\":{\"total\":0.000},\"temperature\":{\"tC\":38.7, \"tF\":101.6}}",
        watts, watts / 233.7);
    return true;
}

static bool switch_get_config(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)plug;
    if (!find_switch(params, error)) {
        return false;
    }
    add(out, "{\"id\":0, \"name\":null,\"initial_state\":\"match_input\", \"auto_on\":false, \"auto_on_delay\":60.00, "
             "\"auto_off\":false, \"auto_off_delay\":60.00,\"power_limit\":3000,\"voltage_limit\":280,"
             "\"autorecover_voltage_errors\":false,\"current_limit\":13.000,\"reverse\":false}");
    return true;
}

static bool sys_get_status(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)params;
    (void)error;
    int64_t unix_s = plug_ms_at(plug, plug->clock->us) / 1000;
    add(out, "{\"mac\":\"000000000000\",\"restart_required\":false,");
    if (plug->time_known) {
        sim_date_t date = sim_date(unix_s, offset_s(plug, unix_s));
        add(out, "\"time\":\"%02d:%02d\",\"unixtime\":%" PRId64 ",", date.hour, date.minute, unix_s);
    } else {
        add(out, "\"time\":null,\"unixtime\":null,");
    }
    add(out, "\"last_sync_ts\":null,\"uptime\":%" PRId64 ",\"ram_size\":260000,\"ram_free\":120000,"
             "\"ram_min_free\":100000,\"fs_size\":1048576,\"fs_free\":700000,\"cfg_rev\":%d,\"kvs_rev\":%d,"
             "\"schedule_rev\":%d,\"webhook_rev\":0,\"btrelay_rev\":0,\"bthc_rev\":0,\"available_updates\":{},"
             "\"reset_reason\":3,\"utc_offset\":%d}",
        (plug->clock->us - plug->boot_us) / 1000000, plug->cfg_rev, plug->kvs_rev, plug->schedule_rev,
        offset_s(plug, unix_s));
    return true;
}

static bool sys_set_time(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    const cJSON *time = cJSON_GetObjectItemCaseSensitive(params, "unixtime");
    if (!cJSON_IsNumber(time)) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'unixtime'!");
    }
    plug->time_known = true;
    set_clock(plug, llround(time->valuedouble * 1000));
    add(out, "null");
    return true;
}

static bool sys_set_config(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    const cJSON *config = cJSON_GetObjectItemCaseSensitive(params, "config");
    const cJSON *location = cJSON_GetObjectItemCaseSensitive(config, "location");
    const cJSON *zone = cJSON_GetObjectItemCaseSensitive(location, "tz");
    if (!zone) {
        return not_simulated(error, INVALID_ARGUMENT, "Sys.SetConfig sans location.tz");
    }
    const char *name = cJSON_GetStringValue(zone);
    if (name && strcmp(name, "Europe/Paris") != 0) {
        return not_simulated(error, INVALID_ARGUMENT, name);
    }
    plug->paris = name != NULL;
    plug->cfg_rev++;
    add(out, "{\"restart_required\":false}");
    return true;
}

static bool sys_get_config(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)params;
    (void)error;
    add(out, "{\"device\":{\"name\":null,\"mac\":\"000000000000\",\"fw_id\":\"" FIRMWARE_ID "\"},"
             "\"location\":{\"tz\":%s,\"lat\":null,\"lon\":null},\"cfg_rev\":%d}",
        plug->paris ? "\"Europe/Paris\"" : "null", plug->cfg_rev);
    return true;
}

static bool schedule_create(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    sim_plug_job_t *slot = find_job(plug, 0);
    if (!slot) {
        return refuse(error, RESOURCE_EXHAUSTED, "Job limit reached!");
    }
    sim_plug_job_t job = {0};
    if (!read_job(plug, params, &job, true, error)) {
        return false;
    }
    // Le plus petit numéro libre (supposé). Après DeleteAll, la vraie prise repart de 1.
    for (job.id = 1; find_job(plug, job.id); job.id++) {
    }
    *slot = job;
    add(out, "{\"id\":%d,\"rev\":%d}", job.id, ++plug->schedule_rev);
    return true;
}

static bool find_existing(sim_plug_t *plug, const cJSON *params, sim_plug_job_t **job, rpc_error_t *error)
{
    int id;
    if (!find_id(params, &id, error)) {
        return false;
    }
    *job = id > 0 ? find_job(plug, id) : NULL;
    return *job || refuse(error, NOT_FOUND, "Argument 'id', value %d not found!", id);
}

static bool schedule_update(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    sim_plug_job_t *job;
    if (!find_existing(plug, params, &job, error)) {
        return false;
    }
    sim_plug_job_t changed = *job;
    if (!read_job(plug, params, &changed, false, error)) {
        return false;
    }
    *job = changed;
    add(out, "{\"rev\":%d}", ++plug->schedule_rev);
    return true;
}

static bool schedule_delete(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    sim_plug_job_t *job;
    if (!find_existing(plug, params, &job, error)) {
        return false;
    }
    *job = (sim_plug_job_t){0};
    add(out, "{\"rev\":%d}", ++plug->schedule_rev);
    return true;
}

static bool schedule_delete_all(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)params;
    (void)error;
    memset(plug->jobs, 0, sizeof(plug->jobs));
    add(out, "{\"rev\":%d}", ++plug->schedule_rev);
    return true;
}

static bool schedule_list(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)params;
    (void)error;
    const char *comma = "";
    add(out, "{\"jobs\":[");
    for (int id = 1, left = sim_plug_job_count(plug); left; id++) {
        const sim_plug_job_t *job = find_job(plug, id);
        if (job) {
            add(out, "%s{\"id\":%d,\"enable\":%s,\"timespec\":\"%s\",\"calls\":%s}", comma, id,
                job->enable ? "true" : "false", job->timespec, job->calls);
            comma = ",";
            left--;
        }
    }
    add(out, "], \"rev\":%d}", plug->schedule_rev);
    return true;
}

static bool kvs_set(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    if (!set_value(plug, params, true, error)) {
        return false;
    }
    add(out, "{\"etag\":\"0\",\"rev\":%d}", plug->kvs_rev);
    return true;
}

static bool kvs_delete(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    const char *key;
    if (!find_key(params, &key, error)) {
        return false;
    }
    sim_plug_value_t *value = find_value(plug, key);
    if (!value) {
        return refuse(error, NOT_FOUND, "Argument 'key', value '%s' not found!", key);
    }
    value->key[0] = '\0';
    add(out, "{\"rev\":%d}", ++plug->kvs_rev);
    return true;
}

// Le filtre `match` ne gère qu'une étoile finale. La forme exacte de la réponse est supposée.
static bool kvs_get_many(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    const char *match = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(params, "match"));
    match = match ? match : "*";
    size_t length = strcspn(match, "*");
    if (strcmp(match + length, "*") != 0) {
        return not_simulated(error, INVALID_ARGUMENT, match);
    }
    int total = 0;
    add(out, "{\"items\":[");
    for (int i = 0; i < SIM_PLUG_KEYS; i++) {
        const sim_plug_value_t *value = &plug->values[i];
        if (value->key[0] && strncmp(value->key, match, length) == 0) {
            add(out, "%s{\"key\":\"%s\",\"etag\":\"0\",\"value\":%s}", total++ ? "," : "", value->key,
                value->value);
        }
    }
    add(out, "],\"offset\":0,\"total\":%d}", total);
    return true;
}

static bool wifi_set_config(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    const cJSON *config = cJSON_GetObjectItemCaseSensitive(params, "config");
    if (!config) {
        return refuse(error, INVALID_ARGUMENT, "Missing required argument 'config'!");
    }
    const cJSON *ap = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(config, "ap"), "enable");
    const cJSON *sta = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(config, "sta"), "enable");
    plug->ap_enabled = ap ? cJSON_IsTrue(ap) : plug->ap_enabled;
    plug->sta_enabled = sta ? cJSON_IsTrue(sta) : plug->sta_enabled;
    plug->cfg_rev++;
    add(out, "{\"restart_required\":false}");
    return true;
}

static bool wifi_get_config(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)params;
    (void)error;
    add(out, "{\"ap\":{\"ssid\":\"ShellyPlugMG3-000000000000\",\"is_open\":true, \"enable\":%s, "
             "\"range_extender\": {\"enable\":false}},\"sta\":{\"ssid\":null,\"is_open\":true, \"enable\":%s, "
             "\"ipv4mode\":\"dhcp\",\"ip\":null,\"netmask\":null,\"gw\":null,\"nameserver\":null},"
             "\"sta1\":{\"ssid\":null,\"is_open\":true, \"enable\":false, \"ipv4mode\":\"dhcp\",\"ip\":null,"
             "\"netmask\":null,\"gw\":null,\"nameserver\":null},\"roam\":{\"rssi_thr\":-80,\"interval\":60}}",
        plug->ap_enabled ? "true" : "false", plug->sta_enabled ? "true" : "false");
    return true;
}

static bool get_device_info(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)plug;
    (void)params;
    (void)error;
    add(out, "{\"name\":null,\"id\":\"" NAME "\",\"mac\":\"000000000000\",\"slot\":1,\"model\":\"S3PL-30110EU\","
             "\"gen\":3,\"fw_id\":\"" FIRMWARE_ID "\",\"ver\":\"1.8.99-plugmg3prod0\",\"app\":\"PlugMG3\","
             "\"auth_en\":false,\"auth_domain\":null,\"matter\":true,\"enhanced_security\":false}");
    return true;
}

static bool reboot(sim_plug_t *plug, const cJSON *params, writer_t *out, rpc_error_t *error)
{
    (void)error;
    const cJSON *delay = cJSON_GetObjectItemCaseSensitive(params, "delay_ms");
    int64_t ms = cJSON_IsNumber(delay) ? delay->valueint : 1000;
    plug->reboot_us = plug->clock->us + ms * 1000 + 1;
    add(out, "null");
    return true;
}

static const struct {
    const char *name;
    method_t run;
} METHODS[] = {
    {"Switch.Set", switch_set},
    {"Switch.Toggle", switch_toggle},
    {"Switch.GetStatus", switch_get_status},
    {"Switch.GetConfig", switch_get_config},
    {"Sys.GetStatus", sys_get_status},
    {"Sys.SetTime", sys_set_time},
    {"Sys.SetConfig", sys_set_config},
    {"Sys.GetConfig", sys_get_config},
    {"Schedule.Create", schedule_create},
    {"Schedule.Update", schedule_update},
    {"Schedule.Delete", schedule_delete},
    {"Schedule.DeleteAll", schedule_delete_all},
    {"Schedule.List", schedule_list},
    {"KVS.Set", kvs_set},
    {"KVS.Delete", kvs_delete},
    {"KVS.GetMany", kvs_get_many},
    {"WiFi.SetConfig", wifi_set_config},
    {"WiFi.GetConfig", wifi_get_config},
    {"Shelly.GetDeviceInfo", get_device_info},
    {"Shelly.Reboot", reboot},
};

// Rend faux si la réponse ne tient pas.
static bool answer(sim_plug_t *plug, const char *request, char *response, size_t size)
{
    cJSON *message = cJSON_Parse(request);
    const cJSON *id = cJSON_GetObjectItemCaseSensitive(message, "id");
    const char *source = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(message, "src"));
    const char *method = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(message, "method"));
    writer_t out = {.text = response, .size = size};
    rpc_error_t error = {0};
    add(&out, "{\"id\":%d,\"src\":\"" NAME "\",\"dst\":\"%s\",", id ? id->valueint : 0, source ? source : "");
    size_t header = out.length;
    add(&out, "\"result\":");
    method_t run = NULL;
    for (size_t i = 0; method && i < sizeof(METHODS) / sizeof(METHODS[0]); i++) {
        run = strcmp(METHODS[i].name, method) == 0 ? METHODS[i].run : run;
    }
    bool done = run ? run(plug, cJSON_GetObjectItemCaseSensitive(message, "params"), &out, &error)
                    : not_simulated(&error, NO_HANDLER, method ? method : request);
    if (!done) {
        out.length = header;
        add(&out, "\"error\":{\"code\":%d,\"message\":\"%s\"}", error.code, error.text);
    }
    add(&out, "}");
    cJSON_Delete(message);
    return out.length < size;
}

// Interface -----------------------------------------------------------------------------------

void sim_plug_init(sim_plug_t *plug, sim_clock_t *clock)
{
    memset(plug, 0, sizeof(*plug));
    plug->clock = clock;
    plug->powered = plug->reachable = plug->ap_enabled = true;
    plug->calls_before_cut = -1;
    plug->drift_ms_per_day = SIM_PLUG_REAL_DRIFT_MS;
    plug->load_watts = 1500;
    boot(plug, clock->us);
}

bool sim_plug_connect(sim_plug_t *plug)
{
    sim_clock_advance(plug->clock, plug->connect_ms);
    catch_up(plug);
    plug->linked = plug->powered && plug->reachable;
    plug->connection_count += plug->linked;
    return plug->linked;
}

void sim_plug_disconnect(sim_plug_t *plug)
{
    plug->linked = false;
}

bool sim_plug_is_connected(sim_plug_t *plug)
{
    catch_up(plug);
    return plug->linked;
}

sim_plug_result_t sim_plug_call(sim_plug_t *plug, const char *request, char *response, size_t size)
{
    TEST_ASSERT_TRUE_MESSAGE(size > 0, "sim_plug_call : réponse sans place");
    response[0] = '\0';
    catch_up(plug);
    if (!plug->linked) {
        return SIM_PLUG_NO_LINK;
    }
    // La demande arrive vite : l'heure donnée à la vraie prise retarde de 0,2 s. Le reste est la réponse.
    int request_ms = plug->call_ms * 2 / 7;
    sim_clock_advance(plug->clock, request_ms);
    catch_up(plug);
    if (!plug->linked) {
        return SIM_PLUG_NO_ANSWER;  // Un redémarrage pendant le message.
    }
    bool cut = plug->calls_before_cut == 0;
    plug->calls_before_cut -= plug->calls_before_cut >= 0;
    plug->linked = !cut;
    if (cut && plug->loss == SIM_PLUG_LOSE_REQUEST) {
        return SIM_PLUG_NO_ANSWER;
    }
    plug->call_count++;
    bool complete = answer(plug, request, response, size);
    sim_clock_advance(plug->clock, plug->call_ms - request_ms);
    if (!complete) {
        fprintf(stderr, "Prise simulée : la réponse ne tient pas dans %zu octets\n", size);
    }
    if (cut || !complete) {
        response[0] = '\0';
        return SIM_PLUG_NO_ANSWER;
    }
    return SIM_PLUG_ANSWERED;
}

void sim_plug_set_reachable(sim_plug_t *plug, bool reachable)
{
    catch_up(plug);
    plug->reachable = reachable;
    plug->linked = plug->linked && reachable;
}

void sim_plug_cut_link_after(sim_plug_t *plug, int calls, sim_plug_loss_t loss)
{
    plug->calls_before_cut = calls;
    plug->loss = loss;
}

void sim_plug_cut_power(sim_plug_t *plug)
{
    catch_up(plug);
    if (plug->powered) {
        boot(plug, plug->clock->us);
        plug->powered = false;
    }
}

void sim_plug_restore_power(sim_plug_t *plug)
{
    if (!plug->powered) {
        plug->powered = true;
        boot(plug, plug->clock->us);
    }
}

// Un appui bref inverse la sortie, sans dérégler l'heure.
void sim_plug_press_button(sim_plug_t *plug)
{
    catch_up(plug);
    if (plug->powered) {
        command(plug, plug->clock->us, !plug->on, 0, NULL, "button");
    }
}

void sim_plug_set_drift(sim_plug_t *plug, double ms_per_day)
{
    catch_up(plug);
    int64_t now_ms = plug_ms_at(plug, plug->clock->us);
    plug->anchor_ms = now_ms;
    plug->anchor_us = plug->clock->us;
    plug->drift_ms_per_day = ms_per_day;
}

bool sim_plug_is_on(sim_plug_t *plug)
{
    catch_up(plug);
    return plug->on;
}

const char *sim_plug_source(sim_plug_t *plug)
{
    catch_up(plug);
    return plug->source;
}

int sim_plug_job_count(const sim_plug_t *plug)
{
    int count = 0;
    for (int i = 0; i < SIM_PLUG_JOBS; i++) {
        count += plug->jobs[i].id != 0;
    }
    return count;
}

bool sim_plug_knows_time(const sim_plug_t *plug)
{
    return plug->time_known;
}

int64_t sim_plug_ms(sim_plug_t *plug)
{
    catch_up(plug);
    return plug_ms_at(plug, plug->clock->us);
}

int sim_plug_change_count(sim_plug_t *plug)
{
    catch_up(plug);
    return plug->change_count;
}

sim_plug_change_t sim_plug_change(sim_plug_t *plug, int index)
{
    catch_up(plug);
    TEST_ASSERT_TRUE_MESSAGE(index >= 0 && index < plug->change_count, "Ce changement n'existe pas");
    return plug->changes[index];
}

void sim_plug_clear_changes(sim_plug_t *plug)
{
    catch_up(plug);
    plug->change_count = 0;
}

bool sim_plug_goes_off_within(sim_plug_t *plug, int hours)
{
    catch_up(plug);
    if (!plug->on) {
        return true;
    }
    // Une copie de la prise, avec sa propre horloge, vit la suite sans contrôleur.
    static sim_plug_t copy;
    sim_clock_t clock = *plug->clock;
    copy = *plug;
    copy.clock = &clock;
    copy.change_count = 0;
    sim_clock_advance(&clock, hours * SIM_HOUR_MS);
    return sim_plug_change_count(&copy) > 0;
}
