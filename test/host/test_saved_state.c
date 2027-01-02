// SPDX-License-Identifier: MPL-2.0
// L'état en flash (PLG-05) : ce qui est écrit se relit, même par un autre firmware, et rien n'est repris d'un texte abîmé.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "random_runs.h"
#include "saved_state.h"
#include "unity.h"

static app_saved_t saved;

// Le premier format livré. Ne pas le changer : un contrôleur mis à jour contient peut-être ce texte.
static const char FIRST_FORMAT[] =
    "{\"program\":{\"today\":20831,\"slots\":[{\"name\":\"Tigre\",\"start\":540,\"end\":600},"
    "{\"name\":\"Été\",\"start\":1080,\"end\":1440}],\"active\":[3,1,0,0,2,0,0]},"
    "\"accepted\":{\"today\":20831,\"slots\":[{\"name\":\"Tigre\",\"start\":540,\"end\":600},"
    "{\"name\":\"Été\",\"start\":1080,\"end\":1440}],\"active\":[1,1,0,0,2,0,0]},"
    "\"record\":{\"sending\":true,\"confirmed\":true,\"date\":20831,"
    "\"schedule\":[{\"minute\":540,\"on\":true,\"duration\":60,\"days\":8192},"
    "{\"minute\":600,\"on\":false,\"duration\":0,\"days\":4294967294}],\"revision\":42,\"useful_until\":1799838000,"
    "\"manual_order\":true,\"off_until\":1799834400,\"time_set_at\":1799820000},"
    "\"causes\":2,\"plug\":{\"type\":1,\"address\":[196,45,0,255,16,2]},\"settings_lost\":true,\"reached\":true,\"contact\":1799830800,\"wifi_until\":1799832600,"
    "\"battery_low\":true,\"clock_verified\":1799827200,\"clock_tried\":1799830000}";

static bool read(const char *text)
{
    return saved_state_read(text, strlen(text), &saved);
}

static void assert_same_text(const char *expected, const app_saved_t *state)
{
    char *text = saved_state_write(state);
    TEST_ASSERT_EQUAL_STRING(expected, text);
    free(text);
}

static void assert_refused(const char *text, size_t size)
{
    static const app_saved_t ZEROS;
    memset(&saved, 0xff, sizeof(saved));
    TEST_ASSERT_FALSE_MESSAGE(saved_state_read(text, size, &saved), text);
    TEST_ASSERT_EQUAL_MEMORY(&ZEROS, &saved, sizeof(saved));
}

// Le premier format, avec un morceau remplacé.
static const char *replaced(const char *old, const char *new)
{
    static char text[sizeof(FIRST_FORMAT) + 200];
    const char *place = strstr(FIRST_FORMAT, old);
    TEST_ASSERT_NOT_NULL_MESSAGE(place, old);
    snprintf(text, sizeof(text), "%.*s%s%s", (int)(place - FIRST_FORMAT), FIRST_FORMAT, new, place + strlen(old));
    return text;
}

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_PLG_05_first_format_is_read(void)
{
    TEST_ASSERT_TRUE(read(FIRST_FORMAT));
    TEST_ASSERT_EQUAL_INT(20831, saved.program.today);
    TEST_ASSERT_EQUAL_INT(2, saved.program.count);
    TEST_ASSERT_EQUAL_STRING("Été", saved.program.slots[1].name);
    TEST_ASSERT_EQUAL_INT(1080, saved.program.slots[1].span.start);
    TEST_ASSERT_EQUAL_INT(DAY_END, saved.program.slots[1].span.end);
    TEST_ASSERT_TRUE(slot_is_active(&saved.program, 1, 0));
    TEST_ASSERT_FALSE(slot_is_active(&saved.accepted, 1, 0));
    TEST_ASSERT_TRUE(slot_is_active(&saved.accepted, 1, 4));
    TEST_ASSERT_TRUE(saved.record.sending && saved.record.confirmed && saved.record.manual_order);
    TEST_ASSERT_EQUAL_INT(20831, saved.record.date);
    TEST_ASSERT_EQUAL_INT(2, saved.record.schedule.count);
    TEST_ASSERT_TRUE(schedule_task_equal((schedule_task_t){540, true, 60, 1 << 13}, saved.record.schedule.tasks[0]));
    TEST_ASSERT_TRUE(schedule_task_equal((schedule_task_t){600, false, 0, 0xfffffffe}, saved.record.schedule.tasks[1]));
    TEST_ASSERT_EQUAL_INT(42, saved.record.revision);
    TEST_ASSERT_EQUAL_INT64(1799838000, saved.record.useful_until);
    TEST_ASSERT_EQUAL_INT64(1799834400, saved.record.off_until);
    TEST_ASSERT_EQUAL_INT64(1799820000, saved.record.time_set_at);
    TEST_ASSERT_EQUAL_UINT(2, saved.causes);
    TEST_ASSERT_TRUE(saved.provisioned && saved.settings_lost && saved.reached && saved.battery_low);
    const plug_address_t ADDRESS = {1, {196, 45, 0, 255, 16, 2}};
    TEST_ASSERT_EQUAL_MEMORY(&ADDRESS, &saved.address, sizeof(ADDRESS));
    TEST_ASSERT_EQUAL_INT64(1799830800, saved.contact_utc);
    TEST_ASSERT_EQUAL_INT64(1799832600, saved.wifi_until);
    TEST_ASSERT_EQUAL_INT64(1799827200, saved.verified_at);
    TEST_ASSERT_EQUAL_INT64(1799830000, saved.tried_at);
    // Écrit par ce firmware, c'est le même texte. À remplacer par une comparaison des champs quand le format changera.
    assert_same_text(FIRST_FORMAT, &saved);
}

static int64_t any_date(random_t *random)
{
    return random_chance(random, 20) ? 0 : INT64_C(1767225600) + random_between(random, 0, 2000000000);
}

static void fill_program(random_t *random, program_t *program, int count)
{
    *program = (program_t){.today = random_between(random, 0, 40000)};
    for (int i = 0; i < count; i++) {
        char name[SLOT_NAME_SIZE] = {'A' + i, '"', '\\', '\n'}; // Ce que JSON doit échapper.
        memset(name + 4, 'x', random_between(random, 0, SLOT_NAME_SIZE - 5));
        int start = random_between(random, 0, 280) * SLOT_STEP;
        TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_add(program, name, (span_t){start, start + SLOT_MIN}));
    }
    for (int day = 0; day < DAY_COUNT; day++) {
        program->active[day] = random_between(random, 0, (1 << count) - 1);
    }
}

static void write_then_read(random_t *random)
{
    app_saved_t state = {
        .record = {.sending = random_chance(random, 50),
                   .confirmed = random_chance(random, 50),
                   .date = random_between(random, 0, 40000),
                   .revision = random_chance(random, 10) ? INT32_MAX : random_between(random, 0, 1000000),
                   .useful_until = any_date(random),
                   .manual_order = random_chance(random, 50),
                   .off_until = any_date(random),
                   .time_set_at = any_date(random)},
        .causes = random_between(random, 0, 1023),
        .provisioned = random_chance(random, 50),
        .settings_lost = random_chance(random, 50),
        .reached = random_chance(random, 50),
        .contact_utc = any_date(random),
        .wifi_until = any_date(random),
        .battery_low = random_chance(random, 50),
        .verified_at = any_date(random),
        .tried_at = any_date(random),
    };
    fill_program(random, &state.program, random_between(random, SLOT_COUNT_MIN, SLOT_MAX));
    fill_program(random, &state.accepted, random_between(random, 0, SLOT_MAX)); // Vide avant le premier échange.
    state.record.schedule.count = random_between(random, 0, SCHEDULE_TASK_MAX);
    for (int i = 0; i < state.record.schedule.count; i++) {
        state.record.schedule.tasks[i] = (schedule_task_t){random_between(random, 0, DAY_END - 1), random_chance(random, 50),
                                                           random_between(random, 0, 2 * DAY_END),
                                                           random_between(random, 0, INT32_MAX) * 2u};
    }
    char *text = saved_state_write(&state);
    TEST_ASSERT_NOT_NULL(text);
    TEST_ASSERT_TRUE_MESSAGE(read(text), text);
    TEST_ASSERT_EQUAL_INT(state.program.today, saved.program.today);
    TEST_ASSERT_TRUE(program_equal(&state.program, &saved.program));
    TEST_ASSERT_TRUE(program_equal(&state.accepted, &saved.accepted));
    TEST_ASSERT_TRUE(schedule_equal(&state.record.schedule, &saved.record.schedule));
    assert_same_text(text, &saved); // Tout le reste.
    free(text);
}

static void test_PLG_05_what_is_written_is_read(void)
{
    random_runs(2000, write_then_read);
}

// Une entrée de NVS doit rester petite : chaque enregistrement la récrit.
static void test_largest_text(void)
{
    app_saved_t state = {.contact_utc = INT64_C(253402300799), .provisioned = true};
    for (int i = 0; i < SLOT_MAX; i++) {
        char name[SLOT_NAME_SIZE];
        memset(name, 'a' + i, sizeof(name) - 1);
        name[sizeof(name) - 1] = '\0';
        slot_add(&state.program, name, (span_t){1000, 1440});
    }
    state.accepted = state.program;
    state.record.schedule.count = SCHEDULE_TASK_MAX;
    for (int i = 0; i < SCHEDULE_TASK_MAX; i++) {
        state.record.schedule.tasks[i] = (schedule_task_t){1439, false, 2880, UINT32_MAX};
    }
    char *text = saved_state_write(&state);
    TEST_ASSERT_LESS_THAN(3000, strlen(text));
    free(text);
}

// Un firmware plus récent a ajouté des champs, un plus ancien en avait moins.
static void test_PLG_05_other_versions_are_read(void)
{
    TEST_ASSERT_TRUE(read(replaced("{\"program\"", "{\"future\":{\"a\":[1,null]},\"program\"")));
    assert_same_text(FIRST_FORMAT, &saved);
    TEST_ASSERT_TRUE(read(replaced("\"name\":\"Tigre\"", "\"color\":\"red\",\"name\":\"Tigre\"")));
    assert_same_text(FIRST_FORMAT, &saved);
    TEST_ASSERT_TRUE(read(replaced(",\"time_set_at\":1799820000", "")));
    TEST_ASSERT_EQUAL_INT64(0, saved.record.time_set_at);
    TEST_ASSERT_EQUAL_INT64(1799834400, saved.record.off_until);
    TEST_ASSERT_TRUE(read("{\"program\":{\"slots\":[{\"name\":\"Long\",\"start\":0,\"end\":60},"
                          "{\"name\":\"Balai\",\"start\":0,\"end\":60}]}}"));
    TEST_ASSERT_FALSE(saved.provisioned);
}

static void test_PLG_05_cut_text_is_refused(void)
{
    for (size_t size = 0; size < strlen(FIRST_FORMAT); size++) {
        char *text = malloc(size + 1); // À la taille exacte : lire plus loin ferait échouer le test.
        memcpy(text, FIRST_FORMAT, size);
        char *exact = realloc(text, size ? size : 1);
        static const app_saved_t ZEROS;
        TEST_ASSERT_FALSE(saved_state_read(exact, size, &saved));
        TEST_ASSERT_EQUAL_MEMORY(&ZEROS, &saved, sizeof(saved));
        free(exact);
    }
}

static void test_PLG_05_damaged_text_is_refused(void)
{
    static const char *const CASES[][2] = {
        {"\"Tigre\"", "\"\""},
        {"\"Tigre\"", "12"},
        {"\"Tigre\"", "\"Un nom de plage de plus de 32 octets\""},
        {"\"start\":540", "\"start\":590"},  // Trop courte.
        {"\"start\":540", "\"start\":541"},
        {"\"start\":540", "\"start\":-5"},
        {"\"start\":540", "\"start\":1e300"},
        {"\"start\":540", "\"start\":540.5"},
        {"\"start\":540", "\"start\":\"540\""},
        {"\"active\":[3,", "\"active\":[4,"}, // Une plage qui n'existe pas.
        {"\"active\":[3,", "\"active\":[0,3,"},
        {"\"active\":[3,", "\"active\":[true,"},
        {"\"today\":20831", "\"today\":99999999999"},
        {"\"minute\":540", "\"minute\":1440"},
        {"\"days\":8192", "\"days\":4294967296"},
        {"\"sending\":true", "\"sending\":1"},
        {"\"record\":{", "\"record\":[],\"old\":{"},
        {"\"schedule\":[", "\"schedule\":{},\"old\":["},
        {"\"schedule\":[", "\"schedule\":[3,"},
        {"\"contact\":1799830800", "\"contact\":null"},
        {"[196,45,", "[196,"},
        {"[196,45,", "[196,450,"},
        {"\"type\":1,\"address\"", "\"type\":1,\"old\""}, // Une prise en service sans adresse.
        {"\"program\":", "\"programme\":"},
        {",{\"name\":\"Été\",\"start\":1080,\"end\":1440}],\"active\":[3,1,0,0,2,0,0]", "]"}, // Une seule plage.
    };
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        const char *text = replaced(CASES[i][0], CASES[i][1]);
        assert_refused(text, strlen(text));
    }
    assert_refused("[]", 2);
    assert_refused("null", 4);
}

static int allocations_left;

static void *scarce_malloc(size_t size)
{
    return allocations_left-- > 0 ? malloc(size) : NULL;
}

// Plus de mémoire, à n'importe quel moment : pas de texte incomplet, ni de fuite.
static void test_writing_without_memory_fails(void)
{
    TEST_ASSERT_TRUE(read(FIRST_FORMAT));
    app_saved_t state = saved;
    cJSON_InitHooks(&(cJSON_Hooks){scarce_malloc, free});
    char *text = NULL;
    int count = 0;
    for (; !text; count++) {
        TEST_ASSERT_LESS_THAN_INT(1000, count);
        allocations_left = count;
        text = saved_state_write(&state);
    }
    cJSON_InitHooks(NULL);
    TEST_ASSERT_GREATER_THAN_INT(50, count);
    TEST_ASSERT_EQUAL_STRING(FIRST_FORMAT, text);
    free(text);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_05_first_format_is_read);
    RUN_TEST(test_PLG_05_what_is_written_is_read);
    RUN_TEST(test_largest_text);
    RUN_TEST(test_PLG_05_other_versions_are_read);
    RUN_TEST(test_PLG_05_cut_text_is_refused);
    RUN_TEST(test_PLG_05_damaged_text_is_refused);
    RUN_TEST(test_writing_without_memory_fails);
    return UNITY_END();
}
