// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les fichiers du journal, sur la carte microSD (JRN-01) et dans la mémoire du contrôleur (JRN-03) :
// journal/2026/12/20261231.csv, un par jour. N'utilise que les fonctions POSIX, et marche donc aussi sur
// l'hôte. Les noms tiennent en 8 + 3 caractères : la gestion des noms longs de FAT est inutile.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// En dessous de cette place libre, la prochaine ligne risque de ne pas tenir : une ligne, les titres, et les
// blocs que le système de fichiers prend pour un nouveau jour.
#define JOURNAL_NEED (16 * 1024)

typedef struct {
    const char *root;  // Racine du système de fichiers.
    // Place libre à garder, au moins JOURNAL_NEED. En dessous, on efface les jours les plus anciens.
    int64_t reserve;
    // Place libre en octets, ou -1 si elle est inconnue.
    int64_t (*free_space)(const char *root);
} journal_store_t;

// Fait de la place si la ligne risque de ne pas tenir, puis l'ajoute au fichier du jour local de `utc`. Le
// fichier est refermé aussitôt : une coupure ne perd que la ligne en cours. Faux en cas d'échec.
bool journal_append(const journal_store_t *store, int64_t utc, const char *line);

// Écrit toutes les lignes gardées, de la plus ancienne à la plus récente, ou seulement les incidents.
void journal_print(const journal_store_t *store, FILE *output, bool incidents_only);
