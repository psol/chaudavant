// SPDX-License-Identifier: MPL-2.0
// Les lignes du journal, et celles qui signalent un incident.
#include <stdio.h>
#include <string.h>

#include "journal_event.h"
#include "local_time.h"
#include "sim_clock.h"
#include "unity.h"

#define AT(hour, minute) ((hour) * 60 + (minute))
#define COLUMN_MAX 40

static program_t program;
static plug_record_t record;
static plug_report_t report;
static int64_t utc;
static char line[JOURNAL_LINE_SIZE];
static char cells[JOURNAL_LINE_SIZE], titles[1024];

// Mercredi 13 janvier 2027, 12:00. Plages de tous les jours : 9:00–11:00 et 18:00–19:00. La prise est conforme.
void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    utc = sim_paris_ms(2027, 1, 13, 12, 0, 0) / 1000;
    program = (program_t){0};
    record = (plug_record_t){0};
    slot_add(&program, "Tigre", (span_t){AT(9, 0), AT(11, 0)});
    slot_add(&program, "Musique", (span_t){AT(18, 0), AT(19, 0)});
    program_set_today(&program, local_from_utc(utc).date);
    for (int day = 0; day < DAY_COUNT; day++) {
        slot_set_active(&program, 0, day, true);
        slot_set_active(&program, 1, day, true);
    }
    plug_record_sent(&record, &program, 0, 40);
    report = (plug_report_t){.schedule = record.schedule, .revision = 40, .source = PLUG_SOURCE_TASK,
                             .has_time = true, .time = utc};
}

void tearDown(void)
{
}

static journal_event_t event(journal_kind_t kind)
{
    return (journal_event_t){.kind = kind, .utc = utc, .temperature = 195, .battery = 87};
}

// Une synchronisation, avec la cause que la vraie comparaison trouve.
static journal_event_t sync_event(void)
{
    journal_event_t sync = event(JOURNAL_SYNC);
    sync.sync.program = &program;
    sync.sync.record = &record;
    sync.sync.report = &report;
    sync.sync.causes = plug_check(&program, &record, utc, &report);
    return sync;
}

static int split(char *text, char *found[COLUMN_MAX])
{
    int count = 0;
    text[strcspn(text, "\n")] = '\0';
    for (char *cell = text; cell && count < COLUMN_MAX; count++) {
        found[count] = cell;
        cell = strchr(cell, ';');
        if (cell) {
            *cell++ = '\0';
        }
    }
    return count;
}

static void write_event(journal_event_t written)
{
    size_t length = journal_line(&written, line);
    TEST_ASSERT_EQUAL_size_t(strlen(line), length);
    TEST_ASSERT_EQUAL_PTR(line + length - 1, strchr(line, '\n'));
}

// La case de la dernière ligne écrite, sous ce titre, comme la lirait un tableur.
static const char *cell(const char *title)
{
    char *title_cells[COLUMN_MAX], *line_cells[COLUMN_MAX];
    strcpy(titles, JOURNAL_HEADER + 3); // Sans la marque UTF-8.
    strcpy(cells, line);
    int count = split(titles, title_cells);
    TEST_ASSERT_EQUAL_INT_MESSAGE(count, split(cells, line_cells), line);
    for (int i = 0; i < count; i++) {
        if (!strcmp(title_cells[i], title)) {
            return line_cells[i];
        }
    }
    TEST_FAIL_MESSAGE(title);
    return NULL;
}

#define ASSERT_CELL(expected, title) TEST_ASSERT_EQUAL_STRING(expected, cell(title))

static void test_JRN_01_1_periodic_wake_up(void)
{
    write_event(event(JOURNAL_WAKE_UP));
    ASSERT_CELL("2027-01-13", "Date");
    ASSERT_CELL("12:00:00", "Heure");
    ASSERT_CELL("+01:00", "Décalage UTC");
    ASSERT_CELL("Réveil périodique", "Événement");
    ASSERT_CELL("19,5", "Température (°C)");
    ASSERT_CELL("87", "Batterie (%)");
}

static void test_JRN_01_1_measures(void)
{
    journal_event_t wake = event(JOURNAL_WAKE_UP);
    wake.temperature = -5;
    wake.utc = sim_paris_ms(2027, 7, 1, 0, 0, 0) / 1000;
    write_event(wake);
    ASSERT_CELL("-0,5", "Température (°C)");
    ASSERT_CELL("+02:00", "Décalage UTC");
    ASSERT_CELL("2027-07-01", "Date");
    wake.temperature = JOURNAL_TEMPERATURE_UNKNOWN;
    wake.battery = JOURNAL_BATTERY_UNKNOWN;
    write_event(wake);
    ASSERT_CELL("", "Température (°C)");
    ASSERT_CELL("", "Batterie (%)");
}

static void test_JRN_01_2_sendings_errors_and_clock_corrections(void)
{
    journal_event_t sending = event(JOURNAL_SENDING);
    sending.sending.program = &program;
    sending.sending.day = 1;
    sending.sending.revision = 48;
    sending.sending.confirmed = true;
    write_event(sending);
    ASSERT_CELL("confirmé", "Suite");
    ASSERT_CELL("2027-01-14", "Journée attendue");
    ASSERT_CELL("9:00 allumer 120 min sauf le 13, 11:00 éteindre sauf le 13, 18:00 allumer 60 min sauf le 13, "
                "19:00 éteindre sauf le 13",
                "Programmation attendue");
    ASSERT_CELL("48", "Compteur lu");
    sending.sending.confirmed = false;
    write_event(sending);
    ASSERT_CELL("échec", "Suite");
    ASSERT_CELL("", "Compteur lu");

    journal_event_t order = event(JOURNAL_ORDER);
    order.order.on = true;
    order.order.minutes = 60;
    order.order.confirmed = true;
    write_event(order);
    ASSERT_CELL("allumée", "Sortie attendue");
    ASSERT_CELL("pendant 60 min", "Détail");

    journal_event_t clock = event(JOURNAL_CLOCK);
    clock.clock.plug = false;
    clock.clock.from_server = true;
    clock.clock.had_time = true;
    clock.clock.shift = 241;
    write_event(clock);
    ASSERT_CELL("horloge du contrôleur, d'après le serveur de temps, décalée de +241 s", "Détail");
    clock.clock.plug = true;
    clock.clock.from_server = clock.clock.had_time = false;
    write_event(clock);
    ASSERT_CELL("horloge de la prise, d'après le contrôleur, qui n'avait plus d'heure", "Détail");

    journal_event_t error = event(JOURNAL_ERROR);
    error.error = "réponse; \"illisible\"\n";
    write_event(error);
    ASSERT_CELL("réponse   illisible  ", "Détail");

    journal_event_t unreachable = event(JOURNAL_UNREACHABLE);
    unreachable.unreachable.since = utc - 3600;
    write_event(unreachable);
    ASSERT_CELL("depuis 2027-01-13 11:00:00", "Détail");

    journal_event_t restart = event(JOURNAL_RESTART);
    restart.restart = RESTART_WATCHDOG;
    write_event(restart);
    ASSERT_CELL("firmware bloqué", "Détail");
}

static void test_JRN_01_3_sync_without_difference(void)
{
    report.time = utc + 7;
    write_event(sync_event());
    ASSERT_CELL("conforme", "Suite");
    ASSERT_CELL("", "Causes");
    ASSERT_CELL("2027-01-13 12:00:07", "Heure de la prise");
    ASSERT_CELL("7", "Écart (s)");
    ASSERT_CELL("2027-01-13", "Journée attendue");
    ASSERT_CELL("9:00 allumer 120 min sauf le 12, 11:00 éteindre sauf le 12, 18:00 allumer 60 min sauf le 12, "
                "19:00 éteindre sauf le 12",
                "Programmation attendue");
    ASSERT_CELL("comme attendu", "Programmation lue");
    ASSERT_CELL("40", "Compteur attendu");
    ASSERT_CELL("40", "Compteur lu");
    ASSERT_CELL("éteinte", "Sortie attendue");
    ASSERT_CELL("éteinte", "Sortie lue");
    ASSERT_CELL("tâche", "Origine du dernier ordre");
    ASSERT_CELL("non", "Envoi commencé");
    ASSERT_CELL("2027-01-13", "Journée du dernier envoi");
    ASSERT_CELL("comme attendu", "Programmation du dernier envoi");
    ASSERT_CELL("2027-01-13 19:00:00", "Dernier envoi utile jusqu'à");
    ASSERT_CELL("non", "Dernière commande manuelle");
    ASSERT_CELL("", "Éteinte à la main jusqu'à");
}

static void assert_cause(const char *cause, const char *result)
{
    write_event(sync_event());
    ASSERT_CELL(cause, "Causes");
    ASSERT_CELL(result, "Suite");
}

// Chaque écart provoqué laisse sa cause, et les valeurs qui permettent de la vérifier.
static void test_JRN_01_4_cause_of_each_difference(void)
{
    report.has_time = false;
    assert_cause("coupure de courant", "à corriger");
    ASSERT_CELL("inconnue", "Heure de la prise");
    ASSERT_CELL("", "Écart (s)");

    setUp();
    report.time = utc - 90;
    assert_cause("conflit d'heure", "à corriger");
    ASSERT_CELL("-90", "Écart (s)");

    setUp();
    record.sending = true;
    assert_cause("envoi interrompu", "à corriger");
    ASSERT_CELL("oui", "Envoi commencé");

    setUp();
    utc += 3 * 24 * 60 * 60;
    report.time = utc;
    program_set_today(&program, local_from_utc(utc).date);
    assert_cause("envoi en retard", "à corriger");
    ASSERT_CELL("2027-01-16", "Journée attendue");
    ASSERT_CELL("2027-01-13", "Journée du dernier envoi");
    TEST_ASSERT_NOT_NULL(strstr(cell("Programmation lue"), "sauf le 12"));

    setUp();
    report.schedule.count = 0;
    report.revision = 44;
    assert_cause("programmation inconnue, compteur changé", "problème signalé");
    ASSERT_CELL("aucune tâche", "Programmation lue");
    ASSERT_CELL("40", "Compteur attendu");
    ASSERT_CELL("44", "Compteur lu");

    setUp();
    report.foreign_tasks = true;
    assert_cause("programmation inconnue, compteur inchangé", "problème signalé");
    TEST_ASSERT_NOT_NULL(strstr(cell("Programmation lue"), "que le contrôleur n'écrit pas"));

    setUp();
    report.on = true;
    assert_cause("sortie contraire sans cause connue", "problème signalé");
    ASSERT_CELL("allumée", "Sortie lue");

    report.source = PLUG_SOURCE_BUTTON;
    assert_cause("geste de l'utilisateur", "acceptée");
    ASSERT_CELL("bouton", "Origine du dernier ordre");

    // Plusieurs causes à la fois.
    setUp();
    record.sending = true;
    report.has_time = false;
    assert_cause("envoi interrompu + coupure de courant", "à corriger");
}

static void test_JRN_01_4_first_sending_and_kept_gesture(void)
{
    record = (plug_record_t){.off_until = utc + 3600, .manual_order = true};
    write_event(sync_event());
    ASSERT_CELL("aucun", "Journée du dernier envoi");
    ASSERT_CELL("", "Compteur attendu");
    ASSERT_CELL("oui", "Dernière commande manuelle");
    ASSERT_CELL("2027-01-13 13:00:00", "Éteinte à la main jusqu'à");
}

// La ligne la plus longue garde toutes ses colonnes.
static void test_JRN_01_5_longest_line(void)
{
    program.count = 0;
    for (int i = 0; i < SLOT_MAX; i++) {
        slot_add(&program, "Plage", (span_t){AT(10 + 2 * i, 0), AT(11 + 2 * i, 55)});
        slot_set_active(&program, i, 0, true);
        slot_set_active(&program, i, 1, true);
    }
    plug_record_sent(&record, &program, 1, INT32_MIN);
    record.off_until = record.useful_until;
    record.manual_order = true;
    report.foreign_tasks = true;
    report.revision = INT32_MIN;
    report.schedule.count = SCHEDULE_TASK_MAX;
    for (int i = 0; i < SCHEDULE_TASK_MAX; i++) {
        // Du 1er au 16 : quinze jours exclus, à deux chiffres. Aucune liste n'est plus longue.
        report.schedule.tasks[i] = (schedule_task_t){AT(23, 40 + i), true, 2880, 0x0001fffeu};
    }
    journal_event_t sync = sync_event();
    sync.sync.causes = (PLUG_STATE_UNKNOWN << 1) - 1;
    write_event(sync);
    ASSERT_CELL("oui", "Dernière commande manuelle");
    TEST_ASSERT_LESS_THAN_size_t(JOURNAL_LINE_SIZE - 2, strlen(line));
    printf("Ligne la plus longue : %zu octets.\n", strlen(line));
}

static void assert_incident(bool expected, journal_event_t happened)
{
    TEST_ASSERT_EQUAL(expected, event_is_incident(&happened));
    write_event(happened);
    ASSERT_CELL(expected ? "oui" : "", "Incident");
    TEST_ASSERT_EQUAL(expected, journal_line_is_incident(line));
}

static void test_JRN_03_2_what_is_an_incident(void)
{
    journal_event_t sync = sync_event();
    assert_incident(false, sync);
    sync.sync.causes = PLUG_OUTDATED | PLUG_GESTURE;
    assert_incident(false, sync);
    for (unsigned cause = PLUG_SEND_INTERRUPTED; cause <= PLUG_STATE_UNKNOWN; cause <<= 1) {
        sync.sync.causes = cause | PLUG_GESTURE;
        assert_incident(true, sync);
    }
    assert_incident(true, event(JOURNAL_UNREACHABLE));
    assert_incident(true, event(JOURNAL_RESTART));
    assert_incident(false, event(JOURNAL_WAKE_UP));
    assert_incident(false, event(JOURNAL_ORDER));
    assert_incident(false, event(JOURNAL_CLOCK));
    journal_event_t error = event(JOURNAL_ERROR);
    error.error = "oui;oui";
    assert_incident(false, error);
    TEST_ASSERT_FALSE(journal_line_is_incident("coupée;par;une panne\n"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_JRN_01_1_periodic_wake_up);
    RUN_TEST(test_JRN_01_1_measures);
    RUN_TEST(test_JRN_01_2_sendings_errors_and_clock_corrections);
    RUN_TEST(test_JRN_01_3_sync_without_difference);
    RUN_TEST(test_JRN_01_4_cause_of_each_difference);
    RUN_TEST(test_JRN_01_4_first_sending_and_kept_gesture);
    RUN_TEST(test_JRN_01_5_longest_line);
    RUN_TEST(test_JRN_03_2_what_is_an_incident);
    return UNITY_END();
}
