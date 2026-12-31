// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les essais du ticket #6. Ce fichier ne dépend que de plug_link et de trial_port_t : il se
// vérifie donc sur l'hôte avec une prise simulée.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "plug_link.h"

// Un relevé de l'essai long. Il est gardé en flash : l'essai se poursuit sur un chargeur, loin
// du Mac, et survit à un redémarrage du Metro.
// RECORD_EXACT_GAP : le Metro tenait l'heure d'un serveur de temps.
typedef enum { RECORD_STATE, RECORD_UNREACHABLE, RECORD_GAP, RECORD_RESTART, RECORD_EXACT_GAP } record_kind_t;

typedef struct {
    uint32_t time;    // Secondes Unix.
    int32_t gap_ms;   // Écart entre la prise et le Metro.
    uint8_t kind;
    bool on, wanted;
} record_t;

typedef struct {
    bool active;
    int64_t start_ms, end_ms;
    int64_t first_gap_ms;  // Écart au départ, le Metro étant à l'heure du Mac.
    plug_address_t address;
} long_state_t;

typedef struct {
    int64_t (*now_ms)(void);     // Heure du Metro, donnée par le Mac.
    void (*wait_ms)(int ms);
    bool (*stopped)(void);       // L'essai doit s'arrêter.
    void (*say)(const char *format, ...) __attribute__((format(printf, 1, 2)));
    void (*set_now)(int64_t ms);
    bool (*clock_is_exact)(void);  // Heure reçue d'un serveur de temps.
    void (*save_state)(const long_state_t *state);
    void (*save_record)(const record_t *record);
    // Réseau WiFi temporaire du Metro. share écrit les paramètres de WiFi.SetConfig, mot de passe
    // compris : ne jamais les afficher (SEC-03).
    bool (*share)(char *params, size_t size);
    bool (*wait_guest)(int timeout_ms);
    void (*unshare)(void);
} trial_port_t;

void trial_init(const trial_port_t *port, const plug_address_t *target);

typedef struct {
    const char *name;
    const char *help;
    void (*run)(int argument);
} trial_t;

// Reprend l'essai long après un redémarrage du Metro.
void trial_resume(const long_state_t *state);

extern const trial_t TRIALS[];
extern const int TRIAL_COUNT;
