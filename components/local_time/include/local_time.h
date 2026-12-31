// SPDX-License-Identifier: MPL-2.0
#pragma once

// Heure locale (HOR-02). La bibliothèque C fait le calcul, heure d'été comprise. Ici, on ne fait que passer
// d'une heure Unix aux dates du programme, comptées en jours depuis le 1er janvier 1970.

#include <stdbool.h>
#include <stdint.h>

// Le fuseau de la v1, au format POSIX. Le choix par l'utilisateur vient ensuite (HOR-03).
#define TIMEZONE_PARIS "CET-1CEST,M3.5.0,M10.5.0/3"

// 2026-01-01. Une heure plus ancienne ne vient ni d'une horloge réglée, ni d'un vrai serveur.
#define EARLIEST_UTC INT64_C(1767225600)

typedef struct {
    int32_t date; // Date locale, en jours depuis le 1er janvier 1970.
    int second;   // Secondes depuis 0:00, telles que les montre une horloge.
} local_time_t;

// À appeler une fois au démarrage, avant les autres fonctions.
void local_time_set_zone(const char *zone);

local_time_t local_from_utc(int64_t utc);

// Instant où l'horloge locale montre cette heure. `second` peut dépasser la journée : 24:00 est 0:00 le
// lendemain. Rien n'est garanti pour l'heure supprimée ou répétée au changement d'heure.
int64_t utc_from_local(int32_t date, int second);

// Vrai le jour du passage à l'heure d'été, une fois l'heure changée.
bool summer_time_started_today(int64_t utc);

// Instant du passage à l'heure d'été, s'il a lieu après `from` et au plus tard à `to`. Sinon 0.
// À donner sur moins d'un jour.
int64_t summer_time_start(int64_t from, int64_t to);

int day_of_month(int32_t date); // De 1 à 31.
