// SPDX-License-Identifier: MPL-2.0
// Plages, jours où elles sont actives et union.
#include <string.h>

#include "program.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define SPAN(h1, m1, h2, m2) ((span_t){AT(h1, m1), AT(h2, m2)})

static program_t program;

void setUp(void)
{
    program = (program_t){0};
}

void tearDown(void)
{
}

static void assert_span(span_t expected, span_t actual)
{
    TEST_ASSERT_EQUAL_INT_MESSAGE(expected.start, actual.start, "début");
    TEST_ASSERT_EQUAL_INT_MESSAGE(expected.end, actual.end, "fin");
}

static void add(const char *name, span_t span)
{
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_add(&program, name, span));
}

static void fill(void)
{
    add("Tigre", SPAN(8, 0, 9, 0));
    add("Glacier", SPAN(9, 0, 10, 0));
    add("Objectif", SPAN(10, 0, 15, 0));
    add("Long", SPAN(12, 0, 14, 0));
    add("Musique", SPAN(18, 0, 19, 0));
}

static void test_PLG_01_3_invalid_hours_are_refused(void)
{
    fill();
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_SPAN, slot_set_span(&program, 0, SPAN(8, 0, 8, 10)));
    TEST_ASSERT_EQUAL_MEMORY(&before, &program, sizeof(program));
    program.count = 1;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_SPAN, slot_add(&program, "Balai", SPAN(9, 0, 8, 0)));
    TEST_ASSERT_EQUAL_INT(1, program.count);
}

static void test_PLG_02_union(void)
{
    // Dans tous les ordres : l'union ne dépend pas de l'ordre de création.
    const span_t spans[] = {SPAN(9, 0, 10, 0), SPAN(9, 30, 11, 0), SPAN(18, 0, 19, 0)};
    const int orders[][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (int i = 0; i < 6; i++) {
        setUp();
        for (int j = 0; j < 3; j++) {
            add((const char *[]){"Tigre", "Glacier", "Long"}[j], spans[orders[i][j]]);
            TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_set_active(&program, j, 0, true));
        }
        day_union_t united = day_union(&program, 0);
        TEST_ASSERT_EQUAL_INT(2, united.count);
        assert_span(SPAN(9, 0, 11, 0), united.spans[0]);
        assert_span(SPAN(18, 0, 19, 0), united.spans[1]);
    }
}

static void test_PLG_02_touching_and_nested_slots(void)
{
    fill();
    TEST_ASSERT_EQUAL_INT(0, day_union(&program, 0).count);
    for (int slot = 0; slot < 4; slot++) {
        slot_set_active(&program, slot, 0, true);
    }
    // 8:00–9:00, 9:00–10:00 et 10:00–15:00 se touchent, 12:00–14:00 est à l'intérieur.
    day_union_t united = day_union(&program, 0);
    TEST_ASSERT_EQUAL_INT(1, united.count);
    assert_span(SPAN(8, 0, 15, 0), united.spans[0]);
    TEST_ASSERT_EQUAL_INT(0, day_union(&program, 1).count);
}

static void test_PLG_02_state_matches_active_slots(void)
{
    // Pour chaque choix possible, la prise est allumée à une minute si une plage active la couvre.
    fill();
    for (int active = 0; active < 1 << SLOT_MAX; active++) {
        program.active[0] = active;
        day_union_t united = day_union(&program, 0);
        for (int minute = 0; minute < DAY_END; minute++) {
            bool on = false;
            for (int slot = 0; slot < SLOT_MAX; slot++) {
                span_t span = program.slots[slot].span;
                on |= (active >> slot & 1) && minute >= span.start && minute < span.end;
            }
            if (union_is_on(&united, minute * 60) != on ||
                union_is_on(&united, minute * 60 + 59) != on) {
                TEST_FAIL_MESSAGE("la prise et les plages actives se contredisent");
            }
        }
    }
}

static void test_PLG_04_change_applies_to_every_active_day(void)
{
    add("Long", SPAN(14, 0, 15, 0));
    slot_set_active(&program, 0, 1, true);
    slot_set_active(&program, 0, 4, true);
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_set_span(&program, 0, SPAN(14, 15, 15, 0)));
    for (int day = 0; day < DAY_COUNT; day++) {
        day_union_t united = day_union(&program, day);
        TEST_ASSERT_EQUAL_INT(day == 1 || day == 4, united.count);
        if (united.count) {
            assert_span(SPAN(14, 15, 15, 0), united.spans[0]);
        }
    }
}

static void test_PLG_06_1_sixth_slot_is_refused(void)
{
    fill();
    program.active[2] = 0x15;
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_FULL, slot_add(&program, "Balai", SPAN(20, 0, 21, 0)));
    TEST_ASSERT_EQUAL_MEMORY(&before, &program, sizeof(program));
}

static void test_PLG_06_2_new_slot_is_inactive(void)
{
    // Un reste d'une ancienne plage ne doit pas activer la nouvelle.
    for (int day = 0; day < DAY_COUNT; day++) {
        program.active[day] = 0x1f;
    }
    add("Tigre", SPAN(8, 0, 9, 0));
    for (int day = 0; day < DAY_COUNT; day++) {
        TEST_ASSERT_FALSE(slot_is_active(&program, 0, day));
    }
}

static void test_PLG_06_3_removed_slot_leaves_every_day(void)
{
    for (int removed = 0; removed < SLOT_MAX; removed++) {
        for (int active = 0; active < 1 << SLOT_MAX; active++) {
            setUp();
            fill();
            for (int day = 0; day < DAY_COUNT; day++) {
                program.active[day] = active;
            }
            program_t before = program;
            TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_remove(&program, removed));
            TEST_ASSERT_EQUAL_INT(SLOT_MAX - 1, program.count);
            // Les autres gardent leur nom, leurs heures et leurs jours.
            for (int slot = 0; slot < program.count; slot++) {
                int old = slot + (slot >= removed);
                TEST_ASSERT_EQUAL_MEMORY(&before.slots[old], &program.slots[slot], sizeof(slot_t));
                for (int day = 0; day < DAY_COUNT; day++) {
                    TEST_ASSERT_EQUAL_INT(slot_is_active(&before, old, day),
                                          slot_is_active(&program, slot, day));
                }
            }
            for (int day = 0; day < DAY_COUNT; day++) {
                TEST_ASSERT_EQUAL_INT(0, program.active[day] >> program.count);
            }
        }
    }
}

static void test_PLG_06_4_rename_keeps_hours_and_days(void)
{
    fill();
    program.active[3] = 0x0a;
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_rename(&program, 1, "Lucarne"));
    TEST_ASSERT_EQUAL_STRING("Lucarne", program.slots[1].name);
    assert_span(before.slots[1].span, program.slots[1].span);
    TEST_ASSERT_EQUAL_MEMORY(before.active, program.active, sizeof(program.active));
}

// Le nom seul dit de quelle plage on parle.
static void test_PLG_06_5_two_slots_never_have_the_same_name(void)
{
    add("Tigre", SPAN(8, 0, 9, 0));
    add("Glacier", SPAN(9, 0, 10, 0));
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_TAKEN, slot_add(&program, "Tigre", SPAN(12, 0, 13, 0)));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_TAKEN, slot_rename(&program, 1, "Tigre"));
    TEST_ASSERT_EQUAL_MEMORY(&before, &program, sizeof(program));
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_rename(&program, 0, "Tigre")); // Son propre nom.
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_rename(&program, 1, "tigre"));
}

static void test_PLG_06_bad_name_or_slot_is_refused(void)
{
    char longest[SLOT_NAME_SIZE + 1];
    memset(longest, 'a', SLOT_NAME_SIZE);
    longest[SLOT_NAME_SIZE] = '\0';
    add("Tigre", SPAN(8, 0, 9, 0));
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_NAME, slot_add(&program, "", SPAN(8, 0, 9, 0)));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_NAME, slot_add(&program, longest, SPAN(8, 0, 9, 0)));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_NAME, slot_rename(&program, 0, longest));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_UNKNOWN, slot_rename(&program, 1, "Balai"));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_UNKNOWN, slot_remove(&program, -1));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_UNKNOWN, slot_set_span(&program, 1, SPAN(8, 0, 9, 0)));
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_UNKNOWN, slot_set_active(&program, 0, DAY_COUNT, true));
    TEST_ASSERT_EQUAL_MEMORY(&before, &program, sizeof(program));
    longest[SLOT_NAME_SIZE - 1] = '\0';
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_rename(&program, 0, longest));
}

static void test_AFF_09_1_time_order(void)
{
    add("Long", SPAN(12, 0, 14, 0));
    add("Objectif", SPAN(10, 0, 15, 0));
    add("Glacier", SPAN(9, 0, 10, 0));
    add("Tigre", SPAN(8, 0, 9, 0));
    int order[SLOT_MAX];
    slot_order(&program, order);
    const int expected[] = {3, 2, 1, 0};
    TEST_ASSERT_EQUAL_INT_ARRAY(expected, order, 4);
}

static void test_AFF_09_2_order_ignores_names_and_choices(void)
{
    add("Tigre", SPAN(9, 0, 11, 0));
    add("Balai", SPAN(9, 0, 10, 0));
    add("Annuel", SPAN(9, 0, 11, 0));
    const int expected[] = {1, 0, 2}; // La plus courte, puis la première créée.
    for (int active = 0; active < 8; active++) {
        program.active[0] = active;
        int order[SLOT_MAX];
        slot_order(&program, order);
        TEST_ASSERT_EQUAL_INT_ARRAY(expected, order, 3);
    }
}

// Le passage d'un jour au suivant. Aucun besoin ne le décrit encore.
static void check_days(const unsigned expected[DAY_COUNT], int32_t today)
{
    TEST_ASSERT_EQUAL_INT(today, program.today);
    for (int day = 0; day < DAY_COUNT; day++) {
        for (int slot = 0; slot < SLOT_MAX; slot++) {
            TEST_ASSERT_EQUAL_INT(expected[day] >> slot & 1, slot_is_active(&program, slot, day));
        }
    }
}

static const unsigned week[DAY_COUNT] = {1, 2, 4, 8, 16, 3, 5};

static void start_week(void)
{
    fill();
    program.today = 20000;
    for (int day = 0; day < DAY_COUNT; day++) {
        program.active[day] = week[day];
    }
}

static void test_days_follow_the_date(void)
{
    start_week();
    program_set_today(&program, 20000);
    check_days(week, 20000);
    program_set_today(&program, 20002);
    check_days((unsigned[DAY_COUNT]){4, 8, 16, 3, 5, 0, 0}, 20002);
    program_set_today(&program, 20009);
    check_days((unsigned[DAY_COUNT]){0}, 20009);
    TEST_ASSERT_EQUAL_INT(SLOT_MAX, program.count); // Les plages restent.
}

static void test_days_survive_a_clock_set_back(void)
{
    start_week();
    program_set_today(&program, 19999);
    check_days(week, 20000);
    program_set_today(&program, 19990);
    check_days(week, 19990);
}

static void test_equal_programs(void)
{
    start_week();
    program_t other = program;
    other.today++;
    TEST_ASSERT_TRUE(program_equal(&program, &other));
    slot_set_active(&other, 0, 3, !slot_is_active(&other, 0, 3));
    TEST_ASSERT_FALSE(program_equal(&program, &other));
    other = program;
    other.slots[1].span.end -= SLOT_STEP;
    TEST_ASSERT_FALSE(program_equal(&program, &other));
    other = program;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_rename(&other, 1, "Lucarne"));
    TEST_ASSERT_FALSE(program_equal(&program, &other));
    other = program;
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_remove(&other, SLOT_MAX - 1));
    TEST_ASSERT_FALSE(program_equal(&program, &other));
}

static void test_PLG_07_1_a_new_controller_has_three_slots(void)
{
    program_t new = program_new();
    TEST_ASSERT_EQUAL_INT(3, new.count);
    program_set_today(&new, 20831); // L'heure est lue plus tard : la plage active le reste.
    for (int day = 0; day < DAY_COUNT; day++) {
        TEST_ASSERT_EQUAL_INT(1, day_union(&new, day).count);
        TEST_ASSERT_TRUE(slot_is_active(&new, 0, day));
    }
    program_set_today(&new, 20832); // Ensuite, les jours passent normalement.
    TEST_ASSERT_TRUE(slot_is_active(&new, 0, DAY_COUNT - 2));
    TEST_ASSERT_FALSE(slot_is_active(&new, 0, DAY_COUNT - 1));
}

static void test_PLG_07_2_two_slots_always_remain(void)
{
    program_t program = {0};
    span_t span = {480, 540};
    slot_add(&program, "Tigre", span);
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_FEW, slot_remove(&program, 0));
    slot_add(&program, "Glacier", span);
    slot_add(&program, "Long", span);
    TEST_ASSERT_EQUAL_INT(SLOT_OK, slot_remove(&program, 0));
    program_t before = program;
    TEST_ASSERT_EQUAL_INT(SLOT_REFUSED_FEW, slot_remove(&program, 1));
    TEST_ASSERT_TRUE(program_equal(&before, &program));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_01_3_invalid_hours_are_refused);
    RUN_TEST(test_PLG_02_union);
    RUN_TEST(test_PLG_02_touching_and_nested_slots);
    RUN_TEST(test_PLG_02_state_matches_active_slots);
    RUN_TEST(test_PLG_04_change_applies_to_every_active_day);
    RUN_TEST(test_PLG_06_1_sixth_slot_is_refused);
    RUN_TEST(test_PLG_06_2_new_slot_is_inactive);
    RUN_TEST(test_PLG_06_3_removed_slot_leaves_every_day);
    RUN_TEST(test_PLG_06_4_rename_keeps_hours_and_days);
    RUN_TEST(test_PLG_06_5_two_slots_never_have_the_same_name);
    RUN_TEST(test_PLG_06_bad_name_or_slot_is_refused);
    RUN_TEST(test_AFF_09_1_time_order);
    RUN_TEST(test_AFF_09_2_order_ignores_names_and_choices);
    RUN_TEST(test_days_follow_the_date);
    RUN_TEST(test_days_survive_a_clock_set_back);
    RUN_TEST(test_equal_programs);
    RUN_TEST(test_PLG_07_1_a_new_controller_has_three_slots);
    RUN_TEST(test_PLG_07_2_two_slots_always_remain);
    return UNITY_END();
}
