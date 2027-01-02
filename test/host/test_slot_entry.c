// SPDX-License-Identifier: MPL-2.0
// La saisie des plages : ce que la console affiche, avec la vraie logique du contrôleur.
#include <string.h>

#include "app_scene.h"
#include "slot_dialog.h"
#include "unity.h"

static const char *typed;
static char shown[2048];
static bool mode_works;
static int mode_count;

static char read_character(void)
{
    TEST_ASSERT_NOT_EQUAL_MESSAGE('\0', *typed, "Le dialogue attend un caractère de trop");
    return *typed++;
}

static void write_text(const char *text)
{
    TEST_ASSERT_LESS_THAN(sizeof(shown), strlen(shown) + strlen(text) + 1);
    strcat(shown, text);
}

static bool start_mode(technical_mode_t mode)
{
    if (mode_works) {
        mode_count++;
        if (scene.pending) { // Comme start_technical_mode(), qui attend la fin de l'échange.
            scene_answer();
        }
        scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = mode});
    }
    return mode_works;
}

static void end_mode(void)
{
    mode_count--;
    scene_do((action_t){.type = ACTION_MODE_ENDED});
}

static program_t read_program(void)
{
    return scene.state.program;
}

static slot_result_t change(action_type_t type, const slot_request_t *request)
{
    return scene_request(type, *request);
}

static const slot_dialog_port_t PORT = {read_character, write_text, start_mode, end_mode, read_program, change};

// La commande, puis ce qu'on tape ensuite.
static void run(const char *command, const char *keys)
{
    char words[100], *argv[8];
    strcpy(words, command);
    int argc = 0;
    for (char *word = strtok(words, " "); word; word = strtok(NULL, " ")) {
        argv[argc++] = word;
    }
    shown[0] = '\0';
    typed = keys;
    slot_dialog_run(&PORT, argc, argv);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", typed, "Le dialogue s'est arrêté trop tôt");
    TEST_ASSERT_EQUAL_INT(0, mode_count);
}

#define ASSERT_SHOWN(text) TEST_ASSERT_NOT_NULL_MESSAGE(strstr(shown, text), shown)

void setUp(void)
{
    scene_init();
    scene_wake(ACTION_WOKEN_BY_WHEEL);
    scene_answer();
    mode_works = true;
    mode_count = 0;
    while (scene.state.program.count > SLOT_COUNT_MIN) {
        slot_remove(&scene.state.program, SLOT_COUNT_MIN);
    }
    slot_rename(&scene.state.program, 0, "Lucarne");
    slot_rename(&scene.state.program, 1, "Musique");
    slot_set_span(&scene.state.program, 0, (span_t){9 * 60, 11 * 60});
    slot_set_span(&scene.state.program, 1, (span_t){18 * 60, 24 * 60});
}

void tearDown(void)
{
}

static void test_the_list(void)
{
    run("slots", "");
    TEST_ASSERT_EQUAL_STRING("1 : Lucarne, de 9:00 à 11:00\n2 : Musique, de 18:00 à 24:00\n", shown);
}

static void test_PLG_06_add_rename_and_remove(void)
{
    run("slots add 14:00 15:30", "Été au balcon\n");
    ASSERT_SHOWN("C'est fait.");
    ASSERT_SHOWN("3 : Été au balcon, de 14:00 à 15:30");
    run("slots rename 2", "Glacier\n");
    ASSERT_SHOWN("2 : Glacier, de 18:00 à 24:00");
    run("slots remove 1", "");
    ASSERT_SHOWN("1 : Glacier, de 18:00 à 24:00\n2 : Été au balcon, de 14:00 à 15:30\n");
    TEST_ASSERT_EQUAL_INT(2, scene.state.program.count);
}

// Chaque refus a sa phrase, et rien ne change.
static void test_refusals_are_explained(void)
{
    static const struct {
        const char *command, *keys, *reason;
    } CASES[] = {
        {"slots add 14:00 14:10", "Tigre\n", "au moins 15 minutes"},
        {"slots add 14:00 14:17", "Tigre\n", "pas de 5 minutes"},
        {"slots add 14h 15h", "Tigre\n", "de 0:00 à 24:00"},
        {"slots add 14:0 15:00", "Tigre\n", "de 0:00 à 24:00"},
        {"slots add 14:60 16:00", "Tigre\n", "de 0:00 à 24:00"},
        {"slots add 014:00 15:00", "Tigre\n", "de 0:00 à 24:00"},
        {"slots add 14:00 24:05", "Tigre\n", "de 0:00 à 24:00"},
        {"slots add 14:00 15:00", "Musique\n", "porte déjà ce nom"},
        {"slots add 14:00 15:00", "\n", "vide ou trop long"},
        {"slots add 14:00 15:00", "Un nom de plage de plus de 32 octets\n", "vide ou trop long"},
        {"slots add 14:00 15:00", "Tig\003", "Rien n'est changé"},
        {"slots rename 1", "Musique\n", "porte déjà ce nom"},
        {"slots rename 3", "Tigre\n", "n'existe pas"},
        {"slots rename Lucarne", "Tigre\n", "n'existe pas"},
        {"slots remove 2", "", "au moins deux plages"},
        {"slots remove", "", "slots remove 2"},
        {"slots add 14:00", "", "slots add 14:00 15:30"},
        {"slots help", "", "slots rename 2"},
    };
    program_t before = scene.state.program;
    for (size_t i = 0; i < sizeof(CASES) / sizeof(CASES[0]); i++) {
        run(CASES[i].command, CASES[i].keys);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(shown, CASES[i].reason), shown);
        TEST_ASSERT_TRUE_MESSAGE(program_equal(&before, &scene.state.program), CASES[i].command);
    }
    scene.name_is_wide = true;
    run("slots add 14:00 15:00", "Mmmmmmmmmmmm\n");
    ASSERT_SHOWN("trop large");
    TEST_ASSERT_TRUE(program_equal(&before, &scene.state.program));
}

static void test_nothing_is_asked_while_the_controller_is_busy(void)
{
    mode_works = false;
    run("slots add 14:00 15:00", "");
    ASSERT_SHOWN("occupé");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_the_list);
    RUN_TEST(test_PLG_06_add_rename_and_remove);
    RUN_TEST(test_refusals_are_explained);
    RUN_TEST(test_nothing_is_asked_while_the_controller_is_busy);
    return UNITY_END();
}
