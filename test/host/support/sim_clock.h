// SPDX-License-Identifier: MPL-2.0
#pragma once

// Temps simulé : l'heure n'avance que si le test le demande.
//
//     sim_clock_t clock;
//     sim_clock_init(&clock, sim_paris_ms(2027, 3, 28, 1, 59, 0));
//     sim_clock_advance(&clock, 30 * SIM_DAY_MS);
//     sim_clock_just_before(&clock, deadline_ms);   // 1 ms avant : rien ne doit encore se passer.
//     sim_clock_just_after(&clock, deadline_ms);    // À l'échéance.

#include <stdbool.h>
#include <stdint.h>

#define SIM_SECOND_MS INT64_C(1000)
#define SIM_MINUTE_MS (60 * SIM_SECOND_MS)
#define SIM_HOUR_MS (60 * SIM_MINUTE_MS)
#define SIM_DAY_MS (24 * SIM_HOUR_MS)

typedef struct {
    int64_t start_ms;  // Heure Unix au départ.
    int64_t us;        // Temps écoulé depuis le départ. Ne recule jamais.
} sim_clock_t;

void sim_clock_init(sim_clock_t *clock, int64_t unix_ms);

int64_t sim_clock_ms(const sim_clock_t *clock);  // Heure Unix, en millisecondes.
int64_t sim_clock_us(const sim_clock_t *clock);  // Depuis le départ, comme esp_timer_get_time().

void sim_clock_advance(sim_clock_t *clock, int64_t ms);
void sim_clock_advance_us(sim_clock_t *clock, int64_t us);

// Vont à une heure Unix. Revenir en arrière est une erreur du test, qui échoue.
void sim_clock_go_to(sim_clock_t *clock, int64_t unix_ms);
void sim_clock_just_before(sim_clock_t *clock, int64_t deadline_ms);
void sim_clock_just_after(sim_clock_t *clock, int64_t deadline_ms);

// Heure de Paris ----------------------------------------------------------------------------
//
// Calculée ici, sans la bibliothèque C ni la variable TZ : elle sert de référence aux tests du
// changement d'heure, et ne dépend pas de l'ordinateur.

typedef struct {
    int year, month, day, hour, minute, second;
    int weekday;  // 0 : dimanche.
} sim_date_t;

int sim_paris_offset_s(int64_t unix_s);  // 3600 en hiver, 7200 en été.
sim_date_t sim_date(int64_t unix_s, int offset_s);
sim_date_t sim_paris_date(int64_t unix_ms);

// Heure Unix d'une heure de Paris, en millisecondes. Une heure qui n'existe pas (2:30 fin mars) donne
// 3:30. Une heure qui existe deux fois (2:30 fin octobre) donne la première, celle d'été.
int64_t sim_paris_ms(int year, int month, int day, int hour, int minute, int second);

// Passages à l'heure d'été et à l'heure d'hiver d'une année, en secondes Unix.
int64_t sim_paris_summer_start_s(int year);
int64_t sim_paris_winter_start_s(int year);
