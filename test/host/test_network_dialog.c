// SPDX-License-Identifier: MPL-2.0
// Saisie du réseau WiFi : ce que la console affiche, et ce qui est enregistré.
#include <string.h>

#include "local_time.h"
#include "network_dialog.h"
#include "sim_clock.h"
#include "unity.h"

#define PASSWORD "Lucarne-Glacier-42"

static const char *typed;
static char shown[2048], saved_name[NETWORK_NAME_SIZE], saved_password[NETWORK_PASSWORD_SIZE];
static int save_count, read_count;
static bool save_works;
static server_reading_t reading;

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

static bool mode_works;
static int mode_count; // Modes commencés et pas finis.

static bool save(const char *name, const char *password)
{
    save_count++;
    strcpy(saved_name, name);
    strcpy(saved_password, password);
    return save_works;
}

static server_reading_t read_server(void)
{
    TEST_ASSERT_EQUAL_INT(1, mode_count); // Le contrôleur n'utilise pas le WiFi en même temps.
    read_count++;
    return reading;
}

static bool start_mode(void)
{
    mode_count += mode_works;
    return mode_works;
}

static void end_mode(void)
{
    mode_count--;
}

static const network_dialog_port_t PORT = {read_character, write_text, start_mode, end_mode, save, read_server};

void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    shown[0] = saved_name[0] = saved_password[0] = '\0';
    save_count = read_count = 0;
    save_works = mode_works = true;
    mode_count = 0;
    reading = (server_reading_t){NETWORK_OK, sim_paris_ms(2027, 7, 14, 9, 5, 7) / 1000, 3};
}

void tearDown(void)
{
}

static void run(const char *keys)
{
    shown[0] = '\0';
    typed = keys;
    network_dialog_run(&PORT);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", typed, "Le dialogue s'est arrêté trop tôt");
    TEST_ASSERT_EQUAL_INT(0, mode_count);
}

static void test_SEC_03_password_is_never_shown(void)
{
    for (network_result_t result = NETWORK_OK; result <= NETWORK_FAILED; result++) {
        for (int works = 0; works <= 1; works++) {
            reading.result = result;
            save_works = works;
            run("Tigre\n" PASSWORD "\n");
            TEST_ASSERT_EQUAL_STRING(PASSWORD, saved_password);
            TEST_ASSERT_NOT_NULL(strstr(shown, "Tigre"));
            // Ni en entier, ni en partie.
            for (size_t i = 0; i + 4 <= strlen(PASSWORD); i++) {
                char part[5] = {0};
                memcpy(part, &PASSWORD[i], 4);
                TEST_ASSERT_NULL_MESSAGE(strstr(shown, part), shown);
            }
        }
    }
}

// Rien ne change à l'écran pendant la saisie : même la longueur reste cachée.
static void test_SEC_03_password_length_is_not_shown(void)
{
    char first[sizeof(shown)];
    run("Tigre\n" PASSWORD "\n");
    strcpy(first, shown);
    run("Tigre\n" PASSWORD "abc\177\177\n");
    TEST_ASSERT_EQUAL_STRING(PASSWORD "a", saved_password);
    TEST_ASSERT_EQUAL_STRING(first, shown);
}

static void test_network_is_saved_then_tried(void)
{
    run("La Musique d'été\n" PASSWORD "\n");
    TEST_ASSERT_EQUAL_STRING("La Musique d'été", saved_name);
    TEST_ASSERT_EQUAL_INT(1, read_count);
    TEST_ASSERT_NOT_NULL(strstr(shown, "Connexion réussie. Heure lue : 9:05:07."));
}

static void test_failure_is_explained(void)
{
    reading.result = NETWORK_REFUSED;
    run("Tigre\n" PASSWORD "\n");
    TEST_ASSERT_NOT_NULL(strstr(shown, "Vérifier le mot de passe"));
    TEST_ASSERT_NULL(strstr(shown, "Heure lue"));
}

static void test_open_network(void)
{
    run("Tigre\n\n");
    TEST_ASSERT_EQUAL_INT(1, save_count);
    TEST_ASSERT_EQUAL_STRING("", saved_password);
}

static void test_refused_entries_change_nothing(void)
{
    static const char *const KEYS[] = {
        "\n",             // Pas de nom.
        "Tig\003",        // Ctrl+C.
        "Tigre\nLuc\003",
        "Tigre\nLucarne\n", // 7 caractères.
        "Un nom de réseau de plus de 32 octets\n",
        "Tigre\n0123456789012345678901234567890123456789012345678901234567890123x\n",
    };
    for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
        run(KEYS[i]);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(shown, "Rien n'est changé"), KEYS[i]);
    }
    TEST_ASSERT_EQUAL_INT(0, save_count);
    TEST_ASSERT_EQUAL_INT(0, read_count);
}

static void test_longest_entries(void)
{
    run("01234567890123456789012345678901\n"
        "0123456789012345678901234567890123456789012345678901234567890123\n");
    TEST_ASSERT_EQUAL_INT(32, strlen(saved_name));
    TEST_ASSERT_EQUAL_INT(64, strlen(saved_password));
}

static void test_editing_keys(void)
{
    // Effacer une lettre accentuée retire ses deux octets. Les flèches ne laissent rien.
    run("Glacieré\177\033[Dr\177\033OA\n\033[C" PASSWORD "\n");
    TEST_ASSERT_EQUAL_STRING("Glacier", saved_name);
    TEST_ASSERT_EQUAL_STRING(PASSWORD, saved_password);
}

static void test_nothing_is_asked_while_the_controller_is_busy(void)
{
    mode_works = false;
    run("");
    TEST_ASSERT_NOT_NULL(strstr(shown, "occupé"));
    TEST_ASSERT_EQUAL_INT(0, save_count + read_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_SEC_03_password_is_never_shown);
    RUN_TEST(test_SEC_03_password_length_is_not_shown);
    RUN_TEST(test_network_is_saved_then_tried);
    RUN_TEST(test_failure_is_explained);
    RUN_TEST(test_open_network);
    RUN_TEST(test_refused_entries_change_nothing);
    RUN_TEST(test_longest_entries);
    RUN_TEST(test_editing_keys);
    RUN_TEST(test_nothing_is_asked_while_the_controller_is_busy);
    return UNITY_END();
}
