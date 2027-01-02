// SPDX-License-Identifier: MPL-2.0
#include "saved_state.h"

#include <string.h>

#include "cJSON.h"

// Chaque fonction sert à écrire et à lire : un champ n'est nommé qu'une fois.
typedef struct {
    bool writing;
    bool failed; // Plus de mémoire, ou texte abîmé.
} pass_t;

#define DURATION_MAX (2 * DAY_END)

// Ajoute sans copier le nom, qui est une constante : la mémoire interne est rare.
static void add(pass_t *pass, cJSON *parent, const char *name, cJSON *item)
{
    bool added = name ? cJSON_AddItemToObjectCS(parent, name, item) : cJSON_AddItemToArray(parent, item);
    if (!added) {
        cJSON_Delete(item);
        pass->failed = true;
    }
}

static int64_t read_number(pass_t *pass, const cJSON *item, int64_t min, int64_t max)
{
    // Un nombre de JSON est exact jusqu'à 2^53, bien après l'an 9999.
    if (!cJSON_IsNumber(item) || !(item->valuedouble >= min && item->valuedouble <= max) ||
        item->valuedouble != (double)(int64_t)item->valuedouble) {
        pass->failed = true;
        return 0;
    }
    return item->valuedouble;
}

static int64_t number(pass_t *pass, cJSON *parent, const char *name, int64_t value, int64_t min, int64_t max)
{
    if (pass->writing) {
        add(pass, parent, name, cJSON_CreateNumber(value));
        return value;
    }
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(parent, name);
    return item ? read_number(pass, item, min, max) : 0;
}

static int64_t date(pass_t *pass, cJSON *parent, const char *name, int64_t utc)
{
    const int64_t YEAR_9999 = INT64_C(253402300799);
    return number(pass, parent, name, utc, -YEAR_9999, YEAR_9999);
}

static bool boolean(pass_t *pass, cJSON *parent, const char *name, bool value)
{
    if (pass->writing) {
        add(pass, parent, name, cJSON_CreateBool(value));
        return value;
    }
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(parent, name);
    pass->failed |= item && !cJSON_IsBool(item);
    return cJSON_IsTrue(item);
}

// Un objet ou un tableau. En lecture, NULL s'il manque : ses champs manquent alors aussi.
static cJSON *section(pass_t *pass, cJSON *parent, const char *name, bool array)
{
    if (pass->writing) {
        cJSON *item = array ? cJSON_CreateArray() : cJSON_CreateObject();
        add(pass, parent, name, item);
        return pass->failed ? NULL : item;
    }
    cJSON *item = cJSON_GetObjectItemCaseSensitive(parent, name);
    pass->failed |= item && !(array ? cJSON_IsArray(item) : cJSON_IsObject(item));
    return item;
}

static int list_count(pass_t *pass, const cJSON *list, int count, int max)
{
    if (pass->writing) {
        return count;
    }
    int found = cJSON_GetArraySize(list);
    pass->failed |= found > max;
    return pass->failed ? 0 : found;
}

static cJSON *list_object(pass_t *pass, cJSON *list, int place)
{
    if (pass->writing) {
        return section(pass, list, NULL, false);
    }
    cJSON *item = cJSON_GetArrayItem(list, place);
    pass->failed |= !cJSON_IsObject(item);
    return item;
}

static void slot(pass_t *pass, cJSON *json, slot_t *slot)
{
    if (pass->writing) {
        add(pass, json, "name", cJSON_CreateString(slot->name));
    } else {
        const char *name = cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(json, "name"));
        if (!name || !name[0] || strlen(name) >= sizeof(slot->name)) {
            pass->failed = true;
            return;
        }
        strcpy(slot->name, name);
    }
    slot->span.start = number(pass, json, "start", slot->span.start, 0, DAY_END);
    slot->span.end = number(pass, json, "end", slot->span.end, 0, DAY_END);
    pass->failed |= !pass->writing && !span_is_valid(slot->span);
}

static void program(pass_t *pass, cJSON *json, program_t *program)
{
    program->today = number(pass, json, "today", program->today, INT32_MIN, INT32_MAX);
    cJSON *slots = section(pass, json, "slots", true);
    program->count = list_count(pass, slots, program->count, SLOT_MAX);
    for (int i = 0; i < program->count; i++) {
        slot(pass, list_object(pass, slots, i), &program->slots[i]);
    }
    // Pour chaque jour, un bit par plage.
    cJSON *active = section(pass, json, "active", true);
    int days = list_count(pass, active, DAY_COUNT, DAY_COUNT);
    for (int day = 0; day < days; day++) {
        if (pass->writing) {
            add(pass, active, NULL, cJSON_CreateNumber(program->active[day]));
        } else {
            program->active[day] = read_number(pass, cJSON_GetArrayItem(active, day), 0, (1 << program->count) - 1);
        }
    }
}

static void schedule(pass_t *pass, cJSON *json, schedule_t *schedule)
{
    schedule->count = list_count(pass, json, schedule->count, SCHEDULE_TASK_MAX);
    for (int i = 0; i < schedule->count; i++) {
        schedule_task_t *task = &schedule->tasks[i];
        cJSON *item = list_object(pass, json, i);
        task->minute = number(pass, item, "minute", task->minute, 0, DAY_END - 1);
        task->on = boolean(pass, item, "on", task->on);
        task->duration = number(pass, item, "duration", task->duration, 0, DURATION_MAX);
        task->days = number(pass, item, "days", task->days, 0, UINT32_MAX);
    }
}

static void record(pass_t *pass, cJSON *json, plug_record_t *record)
{
    record->sending = boolean(pass, json, "sending", record->sending);
    record->confirmed = boolean(pass, json, "confirmed", record->confirmed);
    record->date = number(pass, json, "date", record->date, INT32_MIN, INT32_MAX);
    schedule(pass, section(pass, json, "schedule", true), &record->schedule);
    record->revision = number(pass, json, "revision", record->revision, INT32_MIN, INT32_MAX);
    record->useful_until = date(pass, json, "useful_until", record->useful_until);
    record->manual_order = boolean(pass, json, "manual_order", record->manual_order);
    record->off_until = date(pass, json, "off_until", record->off_until);
    record->time_set_at = date(pass, json, "time_set_at", record->time_set_at);
}

// Présente seulement si une prise est en service : l'un ne va pas sans l'autre.
static void plug(pass_t *pass, cJSON *parent, app_saved_t *saved)
{
    if (pass->writing && !saved->provisioned) {
        return;
    }
    cJSON *json = section(pass, parent, "plug", false);
    saved->provisioned = json != NULL;
    if (!json) {
        return;
    }
    plug_address_t *address = &saved->address;
    address->type = number(pass, json, "type", address->type, 0, UINT8_MAX);
    cJSON *bytes = section(pass, json, "address", true);
    const int SIZE = sizeof(address->value);
    pass->failed |= list_count(pass, bytes, SIZE, SIZE) != SIZE;
    for (int i = 0; i < SIZE && !pass->failed; i++) {
        if (pass->writing) {
            add(pass, bytes, NULL, cJSON_CreateNumber(address->value[i]));
        } else {
            address->value[i] = read_number(pass, cJSON_GetArrayItem(bytes, i), 0, UINT8_MAX);
        }
    }
}

static void state(pass_t *pass, cJSON *json, app_saved_t *saved)
{
    program(pass, section(pass, json, "program", false), &saved->program);
    program(pass, section(pass, json, "accepted", false), &saved->accepted);
    record(pass, section(pass, json, "record", false), &saved->record);
    saved->causes = number(pass, json, "causes", saved->causes, 0, UINT32_MAX);
    plug(pass, json, saved);
    saved->settings_lost = boolean(pass, json, "settings_lost", saved->settings_lost);
    saved->reached = boolean(pass, json, "reached", saved->reached);
    saved->contact_utc = date(pass, json, "contact", saved->contact_utc);
    saved->wifi_until = date(pass, json, "wifi_until", saved->wifi_until);
    saved->battery_low = boolean(pass, json, "battery_low", saved->battery_low);
    saved->verified_at = date(pass, json, "clock_verified", saved->verified_at);
    saved->tried_at = date(pass, json, "clock_tried", saved->tried_at);
}

char *saved_state_write(const app_saved_t *saved)
{
    pass_t pass = {.writing = true};
    cJSON *json = cJSON_CreateObject();
    app_saved_t copy = *saved;
    state(&pass, json, &copy);
    char *text = pass.failed ? NULL : cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    return text;
}

bool saved_state_read(const char *text, size_t size, app_saved_t *saved)
{
    pass_t pass = {0};
    memset(saved, 0, sizeof(*saved));
    cJSON *json = cJSON_ParseWithLength(text, size);
    if (cJSON_IsObject(json)) {
        state(&pass, json, saved);
    }
    cJSON_Delete(json);
    // Un contrôleur a toujours des plages (PLG-07) : sans elles, ce texte n'est pas le nôtre.
    bool read = !pass.failed && saved->program.count >= SLOT_COUNT_MIN;
    if (!read) {
        memset(saved, 0, sizeof(*saved));
    }
    return read;
}
