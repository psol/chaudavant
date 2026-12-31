// SPDX-License-Identifier: MPL-2.0
#include "journal_files.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "journal_event.h"
#include "local_time.h"

#define FOLDER "journal"
#define PATH_SIZE 64
#define PRINT_PAUSE_LINES 16

static bool path_print(char path[PATH_SIZE], const char *root, int year, int month, int day)
{
    int length = snprintf(path, PATH_SIZE, "%s/" FOLDER, root);
    if (year) {
        length += snprintf(path + length, length < PATH_SIZE ? PATH_SIZE - length : 0, "/%04d", year);
    }
    if (month && length < PATH_SIZE) {
        length += snprintf(path + length, PATH_SIZE - length, "/%02d", month);
    }
    if (day && length < PATH_SIZE) {
        length += snprintf(path + length, PATH_SIZE - length, "/%04d%02d%02d.csv", year, month, day);
    }
    return length < PATH_SIZE;
}

// Le nombre écrit avec exactement `digits` chiffres au début du texte, ou -1.
static int number(const char *text, int digits)
{
    int value = 0;
    for (int i = 0; i < digits; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return -1;
        }
        value = value * 10 + text[i] - '0';
    }
    return value;
}

// Le jour d'un fichier du journal de ce mois, ou 0 pour un autre fichier. FAT rend l'extension en majuscules.
static int day_of_file(const char *name, int year, int month)
{
    if (strlen(name) != 12 || strcasecmp(name + 8, ".csv") || number(name, 4) != year ||
        number(name + 4, 2) != month) {
        return 0;
    }
    int day = number(name + 6, 2);
    return day > 0 ? day : 0;
}

// Le plus petit nombre de `digits` chiffres, au-dessus de `above`, parmi les noms de ce dossier. INT_MAX si aucun.
static int next_folder(const char *path, int digits, int above)
{
    int next = INT_MAX;
    DIR *folder = opendir(path);
    if (!folder) {
        return next;
    }
    for (struct dirent *entry; (entry = readdir(folder));) {
        int value = (int)strlen(entry->d_name) == digits ? number(entry->d_name, digits) : -1;
        if (value > above && value < next) {
            next = value;
        }
    }
    closedir(folder);
    return next;
}

// Les jours de ce mois qui ont un fichier du journal : le bit 1 pour le 1er, le bit 31 pour le 31.
static uint32_t days_of_month(const char *root, int year, int month)
{
    char path[PATH_SIZE];
    uint32_t days = 0;
    DIR *folder = path_print(path, root, year, month, 0) ? opendir(path) : NULL;
    if (!folder) {
        return 0;
    }
    for (struct dirent *entry; (entry = readdir(folder));) {
        int day = day_of_file(entry->d_name, year, month);
        if (day && day <= 31) {
            days |= 1u << day;
        }
    }
    closedir(folder);
    return days;
}

typedef struct {
    int year, month, day;
} journal_day_t;

// Passe au jour suivant qui a un fichier. Commencer par {0}. Faux s'il n'y en a plus.
static bool next_day(const char *root, journal_day_t *at)
{
    char path[PATH_SIZE];
    for (;;) {
        uint32_t days = at->month ? days_of_month(root, at->year, at->month) : 0;
        while (++at->day <= 31) {
            if (days >> at->day & 1) {
                return true;
            }
        }
        at->day = 0;
        at->month = at->year && path_print(path, root, at->year, 0, 0) ? next_folder(path, 2, at->month) : INT_MAX;
        while (at->month == INT_MAX) {
            at->year = path_print(path, root, 0, 0, 0) ? next_folder(path, 4, at->year) : INT_MAX;
            if (at->year == INT_MAX) {
                return false;
            }
            at->month = path_print(path, root, at->year, 0, 0) ? next_folder(path, 2, 0) : INT_MAX;
        }
    }
}

// Efface le jour le plus ancien, sauf `kept`. Faux si rien n'a été effacé.
static bool delete_oldest_day(const char *root, const char *kept)
{
    char path[PATH_SIZE];
    for (journal_day_t at = {0}; next_day(root, &at);) {
        if (!path_print(path, root, at.year, at.month, at.day) || !strcmp(path, kept) || unlink(path)) {
            continue;
        }
        // Refusé si le dossier contient encore quelque chose.
        if (path_print(path, root, at.year, at.month, 0) && !rmdir(path) &&
            path_print(path, root, at.year, 0, 0)) {
            rmdir(path);
        }
        return true;
    }
    return false;
}

// Garantit la place de la prochaine ligne, tant que le journal lui-même peut en rendre.
static void make_room(const journal_store_t *store, const char *file)
{
    int64_t space = store->free_space(store->root);
    while (space >= 0 && space < store->reserve && delete_oldest_day(store->root, file)) {
        space = store->free_space(store->root);
    }
    // Aujourd'hui remplit tout à lui seul, par exemple si le firmware redémarre sans cesse. Les nouvelles
    // lignes comptent plus que les anciennes : le fichier recommence.
    if (space >= 0 && space < JOURNAL_NEED) {
        unlink(file);
    }
}

static bool make_folder(const char *path)
{
    return !mkdir(path, 0777) || errno == EEXIST;
}

// Ajoute la ligne à la fin du fichier. Une coupure a pu laisser une ligne incomplète : on la termine.
static bool write_line(const char *path, const char *line)
{
    FILE *file = fopen(path, "a+");
    if (!file) {
        return false;
    }
    bool ok = !fseek(file, 0, SEEK_END);
    long size = ok ? ftell(file) : -1;
    ok = size >= 0;
    if (size == 0) {
        ok = fputs(JOURNAL_HEADER, file) >= 0;
    } else if (size > 0) {
        ok = !fseek(file, -1, SEEK_END);
        int last = ok ? fgetc(file) : EOF;
        // Entre une lecture et une écriture, la norme demande un déplacement.
        ok = ok && !fseek(file, 0, SEEK_END) && (last == '\n' || fputc('\n', file) != EOF);
    }
    ok = ok && fputs(line, file) >= 0;
    return !fclose(file) && ok;
}

bool journal_append(const journal_store_t *store, int64_t utc, const char *line)
{
    time_t seconds = (time_t)local_from_utc(utc).date * 24 * 60 * 60;
    struct tm date;
    gmtime_r(&seconds, &date);
    int year = date.tm_year + 1900, month = date.tm_mon + 1;

    char path[PATH_SIZE], file[PATH_SIZE];
    if (year > 9999 || !path_print(file, store->root, year, month, date.tm_mday)) {
        return false;
    }
    // Avant de créer les dossiers : l'effacement peut retirer celui du mois.
    make_room(store, file);
    return path_print(path, store->root, 0, 0, 0) && make_folder(path) &&
           path_print(path, store->root, year, 0, 0) && make_folder(path) &&
           path_print(path, store->root, year, month, 0) && make_folder(path) && write_line(file, line);
}

void journal_print(const journal_store_t *store, FILE *output, bool incidents_only)
{
    static char line[JOURNAL_LINE_SIZE]; // Trop grand pour la pile.
    char path[PATH_SIZE];
    int lines = 0;
    fputs(JOURNAL_HEADER, output);
    for (journal_day_t at = {0}; next_day(store->root, &at);) {
        FILE *file = path_print(path, store->root, at.year, at.month, at.day) ? fopen(path, "r") : NULL;
        if (!file) {
            continue;
        }
        while (fgets(line, sizeof line, file)) {
            // Tout lire par la console prend une demi-minute : on laisse tourner les autres tâches, sinon le chien
            // de garde se plaint.
            if (++lines % PRINT_PAUSE_LINES == 0) {
                usleep(10000);
            }
            // Chaque fichier commence par les mêmes titres.
            if (line[0] != JOURNAL_HEADER[0] && (!incidents_only || journal_line_is_incident(line))) {
                fputs(line, output);
            }
        }
        fclose(file);
    }
}
