// SPDX-License-Identifier: MPL-2.0
// Les fichiers du journal, dans un vrai dossier qui tient lieu de carte microSD ou de mémoire du contrôleur.
#define _XOPEN_SOURCE 700 // nftw
#include "journal_files.h"

#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "journal_event.h"
#include "local_time.h"
#include "sim_clock.h"
#include "unity.h"

static char root[] = "/tmp/journal-XXXXXX";
static int64_t used;     // Taille de tous les fichiers de la carte.
static int64_t capacity; // -1 si la place libre est inconnue.

static int add_size(const char *path, const struct stat *info, int type, struct FTW *walk)
{
    (void)path, (void)walk;
    used += type == FTW_F ? info->st_size : 0;
    return 0;
}

static int64_t free_space(const char *path)
{
    if (capacity < 0) {
        return -1;
    }
    used = 0;
    nftw(path, add_size, 8, FTW_PHYS);
    return used < capacity ? capacity - used : 0;
}

#define RESERVE (1024 * 1024)
#define FLASH_SIZE (512 * 1024)
#define FLASH_RESERVE (2 * JOURNAL_NEED)
static journal_store_t store = {root, RESERVE, free_space};

static int remove_entry(const char *path, const struct stat *info, int type, struct FTW *walk)
{
    (void)info, (void)type, (void)walk;
    return remove(path);
}

void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
    strcpy(root + strlen(root) - 6, "XXXXXX");
    TEST_ASSERT_NOT_NULL(mkdtemp(root));
    capacity = INT64_C(1) << 30;
    store.reserve = RESERVE;
}

void tearDown(void)
{
    nftw(root, remove_entry, 8, FTW_DEPTH | FTW_PHYS);
}

static const char *path_of(const char *name)
{
    static char path[256];
    snprintf(path, sizeof path, "%s/%s", root, name);
    return path;
}

static bool exists(const char *name)
{
    return !access(path_of(name), F_OK);
}

static void put_file(const char *name, const char *text)
{
    FILE *file = fopen(path_of(name), "w");
    TEST_ASSERT_NOT_NULL(file);
    fputs(text, file);
    fclose(file);
}

static bool append(int year, int month, int day, int hour, const char *line)
{
    return journal_append(&store, sim_paris_ms(year, month, day, hour, 0, 0) / 1000, line);
}

static void assert_content(const char *name, const char *after_header)
{
    static char content[4096];
    FILE *file = fopen(path_of(name), "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(file, name);
    content[fread(content, 1, sizeof content - 1, file)] = '\0';
    fclose(file);
    size_t header = strlen(JOURNAL_HEADER);
    TEST_ASSERT_EQUAL_STRING_LEN(JOURNAL_HEADER, content, header);
    TEST_ASSERT_EQUAL_STRING(after_header, content + header);
}

static void test_JRN_01_5_one_file_per_day(void)
{
    TEST_ASSERT_TRUE(append(2026, 12, 31, 0, "a\n"));
    TEST_ASSERT_TRUE(append(2026, 12, 31, 23, "b\n"));
    TEST_ASSERT_TRUE(append(2027, 1, 1, 0, "c\n")); // Minuit à Paris, pas en temps universel.
    assert_content("journal/2026/12/20261231.csv", "a\nb\n");
    assert_content("journal/2027/01/20270101.csv", "c\n");
}

static void test_JRN_01_5_line_cut_by_a_power_loss(void)
{
    append(2027, 1, 13, 8, "a\n");
    append(2027, 1, 13, 9, "coup");
    append(2027, 1, 13, 10, "b\n");
    assert_content("journal/2027/01/20270113.csv", "a\ncoup\nb\n");
}

static void test_JRN_01_6_oldest_day_is_deleted(void)
{
    append(2026, 11, 2, 12, "a\n");
    append(2026, 11, 30, 12, "a\n");
    append(2026, 12, 1, 12, "a\n");
    append(2027, 1, 12, 12, "a\n");
    // Il manque un octet : effacer un jour suffit.
    capacity = capacity - free_space(root) + RESERVE - 1;
    TEST_ASSERT_TRUE(append(2027, 1, 13, 12, "b\n"));
    TEST_ASSERT_FALSE(exists("journal/2026/11/20261102.csv"));
    TEST_ASSERT_TRUE(exists("journal/2026/11/20261130.csv"));
    assert_content("journal/2027/01/20270113.csv", "b\n");

    // Carte remplie par autre chose : tous les jours passés partent, avec leurs dossiers vides.
    capacity = JOURNAL_NEED + 1024;
    TEST_ASSERT_TRUE(append(2027, 1, 13, 13, "c\n"));
    TEST_ASSERT_FALSE(exists("journal/2026"));
    TEST_ASSERT_FALSE(exists("journal/2027/01/20270112.csv"));
    assert_content("journal/2027/01/20270113.csv", "b\nc\n");
}

static void test_JRN_01_6_only_the_journal_is_deleted(void)
{
    static const char *const OTHERS[] = {
        "photo.jpg",
        "journal/notes.txt",
        "journal/2020/05/20200501.csv.bak",
        "journal/2020/05/20200601.csv", // Pas dans le bon mois : le contrôleur ne l'a pas écrit.
        "journal/2026/11/facture.csv",
    };
    append(2026, 11, 2, 12, "a\n");
    mkdir(path_of("journal/2020"), 0777);
    mkdir(path_of("journal/2020/05"), 0777);
    for (size_t i = 0; i < sizeof OTHERS / sizeof OTHERS[0]; i++) {
        put_file(OTHERS[i], "à garder");
    }
    capacity = 0;
    TEST_ASSERT_TRUE(append(2027, 1, 13, 12, "b\n"));
    TEST_ASSERT_FALSE(exists("journal/2026/11/20261102.csv"));
    for (size_t i = 0; i < sizeof OTHERS / sizeof OTHERS[0]; i++) {
        TEST_ASSERT_TRUE_MESSAGE(exists(OTHERS[i]), OTHERS[i]);
    }
}

static void test_JRN_01_6_unknown_free_space(void)
{
    append(2026, 11, 2, 12, "a\n");
    capacity = -1;
    TEST_ASSERT_TRUE(append(2027, 1, 13, 12, "b\n"));
    TEST_ASSERT_TRUE(exists("journal/2026/11/20261102.csv"));
}

static void test_JRN_01_7_no_card(void)
{
    TEST_ASSERT_FALSE(journal_append(&(journal_store_t){"/nulle-part", RESERVE, free_space}, 1800000000, "a\n"));
    // Une carte qui refuse d'écrire.
    put_file("journal", "un fichier à la place du dossier");
    TEST_ASSERT_FALSE(append(2027, 1, 13, 12, "a\n"));
}

static int64_t files_size(void)
{
    free_space(root);
    return used;
}

// Une journée normale : 48 réveils, et autant de synchronisations.
static void write_day(int day, char kind)
{
    static char wake[80], sync[330];
    memset(wake, kind, sizeof wake);
    memset(sync, kind, sizeof sync);
    strcpy(wake + 75, "\n");
    strcpy(sync + 320, "\n");
    int64_t start = sim_paris_ms(2027, 1, day, 0, 0, 0) / 1000;
    for (int i = 0; i < 48; i++) {
        TEST_ASSERT_TRUE(journal_append(&store, start + i * 1800, wake));
        TEST_ASSERT_TRUE(journal_append(&store, start + i * 1800, sync));
        TEST_ASSERT_LESS_OR_EQUAL_INT64(capacity, files_size());
    }
}

static void test_JRN_03_4_a_week_is_kept_and_the_size_is_bounded(void)
{
    capacity = FLASH_SIZE;
    store.reserve = FLASH_RESERVE;
    for (int day = 1; day <= 60; day++) { // Janvier et février.
        write_day(day, 'a');
        char name[64];
        for (int back = 0; back <= 7 && back < day; back++) {
            sim_date_t date = sim_paris_date(sim_paris_ms(2027, 1, day - back, 12, 0, 0));
            snprintf(name, sizeof name, "journal/%d/%02d/%d%02d%02d.csv", date.year, date.month, date.year,
                     date.month, date.day);
            TEST_ASSERT_TRUE_MESSAGE(exists(name), name);
        }
    }
    TEST_ASSERT_FALSE(exists("journal/2027/01"));
}

// Une seule journée remplit toute la place : les dernières lignes sont là quand même.
static void test_JRN_03_4_one_huge_day(void)
{
    capacity = FLASH_SIZE;
    store.reserve = FLASH_RESERVE;
    static char line[1002];
    memset(line, 'a', 1000);
    strcpy(line + 1000, "\n");
    int64_t utc = sim_paris_ms(2027, 1, 13, 12, 0, 0) / 1000;
    for (int i = 0; i < 2000; i++) {
        TEST_ASSERT_TRUE(journal_append(&store, utc, line));
        TEST_ASSERT_LESS_OR_EQUAL_INT64(FLASH_SIZE, files_size());
    }
    TEST_ASSERT_TRUE(journal_append(&store, utc, "fin\n"));
    char *text = NULL;
    size_t size;
    FILE *output = open_memstream(&text, &size);
    journal_print(&store, output, false);
    fclose(output);
    TEST_ASSERT_EQUAL_STRING("\nfin\n", text + size - 5);
    free(text);
}

static void test_JRN_03_6_print_lines_or_incidents(void)
{
    append(2027, 2, 1, 8, "2027-02-01;8;+01:00;Synchronisation;oui;3\n");
    append(2026, 12, 31, 8, "2026-12-31;8;+01:00;Synchronisation;;1\n");
    append(2026, 12, 31, 9, "2026-12-31;9;+01:00;Synchronisation;oui;2\n");
    static const char *const EXPECTED[] = {
        "2026-12-31;8;+01:00;Synchronisation;;1\n2026-12-31;9;+01:00;Synchronisation;oui;2\n"
        "2027-02-01;8;+01:00;Synchronisation;oui;3\n",
        "2026-12-31;9;+01:00;Synchronisation;oui;2\n2027-02-01;8;+01:00;Synchronisation;oui;3\n",
    };
    for (int incidents_only = 0; incidents_only < 2; incidents_only++) {
        char *text = NULL;
        size_t size;
        FILE *output = open_memstream(&text, &size);
        journal_print(&store, output, incidents_only);
        fclose(output);
        TEST_ASSERT_EQUAL_STRING(EXPECTED[incidents_only], text + strlen(JOURNAL_HEADER));
        free(text);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_JRN_01_5_one_file_per_day);
    RUN_TEST(test_JRN_01_5_line_cut_by_a_power_loss);
    RUN_TEST(test_JRN_01_6_oldest_day_is_deleted);
    RUN_TEST(test_JRN_01_6_only_the_journal_is_deleted);
    RUN_TEST(test_JRN_01_6_unknown_free_space);
    RUN_TEST(test_JRN_01_7_no_card);
    RUN_TEST(test_JRN_03_4_a_week_is_kept_and_the_size_is_bounded);
    RUN_TEST(test_JRN_03_4_one_huge_day);
    RUN_TEST(test_JRN_03_6_print_lines_or_incidents);
    return UNITY_END();
}
