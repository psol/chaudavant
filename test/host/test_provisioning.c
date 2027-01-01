// SPDX-License-Identifier: MPL-2.0
// Mise en service, remplacement et WiFi de la prise : ce que la console affiche, et ce que les prises simulées en gardent.
#include <string.h>

#include "plug_dialog.h"
#include "plug_scene.h"
#include "unity.h"

static sim_plug_t *const first = &plug_scene.plugs[0], *const second = &plug_scene.plugs[1];

static const char *typed;
static char shown[2048];
static int in_reach;      // Nombre de prises à portée, à partir de `nearest`.
static int nearest;
static int shown_at_step[3]; // Nombre de messages reçus par la prise à l'annonce de chaque étape.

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
    plug_scene_do((action_t){.type = ACTION_MODE_STARTED, .mode = mode});
    return plug_scene.effects.console_ready;
}

static void end_mode(void)
{
    plug_scene_do_type(ACTION_MODE_ENDED);
}

static bool has_plug(void)
{
    return plug_scene.state.plug.provisioned;
}

static int search(found_plug_t found[PLUG_FOUND_MAX])
{
    for (int i = 0; i < in_reach; i++) {
        found[i] = (found_plug_t){.address.value = {nearest + i}, .rssi = -50 - i};
        strcpy(found[i].name, nearest + i ? "ShellyPlugMG3-2" : "ShellyPlugMG3-1");
    }
    return in_reach;
}

static void (*step_shown)(provisioning_step_t);

static void note_step(provisioning_step_t step)
{
    shown_at_step[step] = plug_scene.plugs[nearest].call_count;
    step_shown(step);
}

static provisioning_result_t provision(const plug_address_t *address, void (*on_step)(provisioning_step_t))
{
    step_shown = on_step;
    provisioning_result_t result = provision_plug(&PLUG_SCENE_PORT, address, note_step);
    if (result == PROVISIONING_DONE) {
        plug_scene.address = *address;
    }
    return result;
}

static void provisioned(void)
{
    plug_scene_do_type(ACTION_PLUG_PROVISIONED);
}

static bool switch_wifi(bool enabled)
{
    return switch_plug_wifi(&PLUG_SCENE_PORT, &plug_scene.address, enabled);
}

static const plug_dialog_port_t PORT = {read_character, write_text, start_mode,  end_mode,   has_plug,
                                        search,         provision,  provisioned, switch_wifi};

void setUp(void)
{
    plug_scene_init_new();
    in_reach = 1;
    nearest = 0;
}

void tearDown(void)
{
}

static void set_up_plug(const char *keys)
{
    shown[0] = '\0';
    typed = keys;
    plug_dialog_provision(&PORT);
    TEST_ASSERT_EQUAL_STRING_MESSAGE("", typed, "Le dialogue s'est arrêté trop tôt");
}

static void switch_wifi_with_console(bool enabled)
{
    shown[0] = '\0';
    plug_dialog_wifi(&PORT, enabled);
}

static bool wifi_is_off(const sim_plug_t *plug)
{
    return !plug->ap_enabled && !plug->sta_enabled;
}

// Choisir, modifier et vérifier sans aucun réseau : ni serveur de temps, ni WiFi.
static void test_SRV_01_1_daily_use_without_network(void)
{
    plug_scene.server_answers = false;
    set_up_plug("");
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    plug_scene_go_to(12, 1);
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    TEST_ASSERT_FALSE(sim_plug_is_on(first));
    TEST_ASSERT_TRUE(wifi_is_off(first));
}

static void test_SRV_01_2_first_schedule_runs(void)
{
    set_up_plug("");
    plug_scene_stop();
    plug_scene_wait(24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(4, sim_plug_change_count(first));
    TEST_ASSERT_INT64_WITHIN(60000, sim_paris_ms(2027, 1, 13, 9, 0, 0), sim_plug_change(first, 0).at_ms);
    TEST_ASSERT_INT64_WITHIN(60000, sim_paris_ms(2027, 1, 13, 19, 0, 0), sim_plug_change(first, 3).at_ms);
}

static void test_SRV_01_2_first_schedule_runs_during_a_slot(void)
{
    plug_scene_go_to(9, 15);
    set_up_plug("");
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
}

static void test_SRV_02_1_new_plug_runs_the_same_program(void)
{
    set_up_plug("");
    plug_scene_toggle(OBJECTIF);
    plug_scene_wait(MINUTE_MS);
    program_t program = plug_scene.state.program;
    nearest = 1;
    set_up_plug("");
    TEST_ASSERT_TRUE(program_equal(&program, &plug_scene.state.program));
    TEST_ASSERT_TRUE(plug_scene.state.plug.record.confirmed);
    plug_scene_stop();
    plug_scene_wait(24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(6, sim_plug_change_count(second));
}

static void test_SRV_02_2_old_plug_is_left_alone(void)
{
    set_up_plug("");
    nearest = 1;
    set_up_plug("");
    int connections = first->connection_count;
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(sim_plug_is_on(second));
    TEST_ASSERT_FALSE(sim_plug_is_on(first));
    plug_scene_wait(24 * 60 * MINUTE_MS);
    TEST_ASSERT_EQUAL_INT(connections, first->connection_count);
}

static void test_SRV_02_failed_replacement_keeps_the_old_plug(void)
{
    set_up_plug("");
    nearest = 1;
    sim_plug_cut_link_after(second, 3, SIM_PLUG_LOSE_REQUEST);
    set_up_plug("");
    TEST_ASSERT_NOT_NULL(strstr(shown, "Échec"));
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
}

static void test_SRV_04_1_steps_are_announced_before_they_start(void)
{
    set_up_plug("");
    const char *search_step = strstr(shown, "Étape 1 sur 3"), *time_step = strstr(shown, "Étape 2 sur 3"),
               *wifi_step = strstr(shown, "Étape 3 sur 3"), *result = strstr(shown, "Mise en service réussie");
    TEST_ASSERT_TRUE(search_step && search_step < time_step && time_step < wifi_step && wifi_step < result);
    TEST_ASSERT_EQUAL_INT(1, shown_at_step[PROVISIONING_TIME]); // Seul le modèle est lu.
    TEST_ASSERT_GREATER_THAN_INT(shown_at_step[PROVISIONING_TIME], shown_at_step[PROVISIONING_WIFI]);
}

// La liaison coupe à chaque message : la console dit l'échec, et un second essai réussit.
static void test_SRV_04_1_failure_is_announced(void)
{
    set_up_plug("");
    int total = first->call_count;
    for (int calls = 0; calls < 8; calls++) {
        setUp();
        sim_plug_cut_link_after(first, calls, calls % 2 ? SIM_PLUG_LOSE_ANSWER : SIM_PLUG_LOSE_REQUEST);
        set_up_plug("");
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(shown, "Échec : la prise ne répond pas"), shown);
        TEST_ASSERT_NULL(strstr(shown, "réussie"));
        TEST_ASSERT_FALSE(has_plug());
        set_up_plug("");
        TEST_ASSERT_NOT_NULL(strstr(shown, "réussie"));
    }
    TEST_ASSERT_GREATER_THAN_INT(8, total);
}

static void test_SRV_04_1_no_plug_in_reach(void)
{
    in_reach = 0;
    set_up_plug("");
    TEST_ASSERT_NOT_NULL(strstr(shown, "aucune prise trouvée"));
    TEST_ASSERT_EQUAL_INT(MODE_NONE, plug_scene.state.mode.kind);
}

static void test_SRV_04_2_plug_is_ready(void)
{
    set_up_plug("");
    TEST_ASSERT_INT64_WITHIN(2000, sim_clock_ms(&plug_scene.clock), sim_plug_ms(first));
    TEST_ASSERT_TRUE(first->paris);
    TEST_ASSERT_TRUE(wifi_is_off(first));
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
}

static void test_SRV_04_choosing_among_plugs(void)
{
    in_reach = 2;
    set_up_plug("2\n");
    TEST_ASSERT_TRUE(wifi_is_off(second));
    TEST_ASSERT_EQUAL_INT(0, first->connection_count);
    static const char *const KEYS[] = {"3\n", "0\n", "\n", "a\n", "\003"};
    for (size_t i = 0; i < sizeof(KEYS) / sizeof(KEYS[0]); i++) {
        set_up_plug(KEYS[i]);
        TEST_ASSERT_NOT_NULL(strstr(shown, "Rien n'est changé"));
    }
    TEST_ASSERT_EQUAL_INT(0, first->connection_count);
}

static void test_SRV_04_3_wifi_is_switched_on_and_shown(void)
{
    set_up_plug("");
    switch_wifi_with_console(true);
    TEST_ASSERT_TRUE(first->ap_enabled);
    TEST_ASSERT_NOT_NULL(strstr(shown, "WiFi de la prise est actif"));
    TEST_ASSERT_EQUAL_INT(MODE_PLUG_WIFI, plug_scene.state.mode.kind);
}

static void test_SRV_04_4_schedule_runs_while_wifi_is_on(void)
{
    set_up_plug("");
    plug_scene_go_to(8, 50);
    switch_wifi_with_console(true);
    plug_scene_go_to(9, 1);
    TEST_ASSERT_TRUE(first->ap_enabled);
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
}

static void test_SRV_04_5_wifi_goes_off_after_30_minutes(void)
{
    set_up_plug("");
    switch_wifi_with_console(true);
    plug_scene_wait(28 * MINUTE_MS);
    TEST_ASSERT_TRUE(first->ap_enabled);
    plug_scene_wait(2 * MINUTE_MS);
    TEST_ASSERT_TRUE(wifi_is_off(first));
}

// Même si le contrôleur a redémarré, ou si la prise ne répondait pas à ce moment-là.
static void test_SRV_04_5_wifi_goes_off_whatever_happens(void)
{
    set_up_plug("");
    switch_wifi_with_console(true);
    plug_scene_stop();
    plug_scene_wait(10 * MINUTE_MS);
    plug_scene_restart(ACTION_WOKEN_BY_CLOCK);
    sim_plug_set_reachable(first, false);
    plug_scene_wait(25 * MINUTE_MS);
    sim_plug_set_reachable(first, true);
    TEST_ASSERT_TRUE(first->ap_enabled);
    plug_scene_wait(31 * MINUTE_MS);
    TEST_ASSERT_TRUE(wifi_is_off(first));
}

static void test_SRV_04_6_controller_drives_the_plug_again(void)
{
    set_up_plug("");
    switch_wifi_with_console(true);
    switch_wifi_with_console(false);
    TEST_ASSERT_NOT_NULL(strstr(shown, "est coupé"));
    TEST_ASSERT_TRUE(wifi_is_off(first));
    TEST_ASSERT_EQUAL_INT(MODE_NONE, plug_scene.state.mode.kind);
    plug_scene_order(BUTTON_TURN_ON);
    TEST_ASSERT_TRUE(sim_plug_is_on(first));
}

static void test_wifi_without_plug(void)
{
    switch_wifi_with_console(true);
    TEST_ASSERT_NOT_NULL(strstr(shown, "Aucune prise"));
}

static void test_SEC_01_wifi_is_cut_by_provisioning(void)
{
    first->sta_enabled = true;
    TEST_ASSERT_TRUE(first->ap_enabled);
    set_up_plug("");
    TEST_ASSERT_TRUE(wifi_is_off(first));
    sim_plug_cut_power(first);
    sim_plug_restore_power(first);
    TEST_ASSERT_TRUE(wifi_is_off(first));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_SRV_01_1_daily_use_without_network);
    RUN_TEST(test_SRV_01_2_first_schedule_runs);
    RUN_TEST(test_SRV_01_2_first_schedule_runs_during_a_slot);
    RUN_TEST(test_SRV_02_1_new_plug_runs_the_same_program);
    RUN_TEST(test_SRV_02_2_old_plug_is_left_alone);
    RUN_TEST(test_SRV_02_failed_replacement_keeps_the_old_plug);
    RUN_TEST(test_SRV_04_1_steps_are_announced_before_they_start);
    RUN_TEST(test_SRV_04_1_failure_is_announced);
    RUN_TEST(test_SRV_04_1_no_plug_in_reach);
    RUN_TEST(test_SRV_04_2_plug_is_ready);
    RUN_TEST(test_SRV_04_choosing_among_plugs);
    RUN_TEST(test_SRV_04_3_wifi_is_switched_on_and_shown);
    RUN_TEST(test_SRV_04_4_schedule_runs_while_wifi_is_on);
    RUN_TEST(test_SRV_04_5_wifi_goes_off_after_30_minutes);
    RUN_TEST(test_SRV_04_5_wifi_goes_off_whatever_happens);
    RUN_TEST(test_SRV_04_6_controller_drives_the_plug_again);
    RUN_TEST(test_wifi_without_plug);
    RUN_TEST(test_SEC_01_wifi_is_cut_by_provisioning);
    return UNITY_END();
}
