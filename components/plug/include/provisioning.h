// SPDX-License-Identifier: MPL-2.0
#pragma once

// La mise en service d'une prise, neuve ou de remplacement (SRV-01, SRV-02, SRV-04). Les étapes sont dans specs/design.md.
// La première, la recherche, se fait avant : elle donne l'adresse.

#include <stdbool.h>

#include "plug_port.h"

#define PLUG_NAME_SIZE 32
#define PLUG_FOUND_MAX 8

// Une prise à portée.
typedef struct {
    plug_address_t address;
    char name[PLUG_NAME_SIZE];
    int8_t rssi; // Force du signal, en dBm : la plus proche est en général la plus proche de 0.
} found_plug_t;

typedef enum {
    PROVISIONING_SEARCH,
    PROVISIONING_TIME, // Mise à l'heure.
    PROVISIONING_WIFI, // Coupure du WiFi de la prise (SEC-01).
} provisioning_step_t;

typedef enum {
    PROVISIONING_DONE,
    PROVISIONING_NO_TIME,     // Le contrôleur n'a pas l'heure, et le serveur ne répond pas.
    PROVISIONING_NO_ANSWER,   // La prise ne répond pas, ou plus.
    PROVISIONING_UNSUPPORTED, // Un autre modèle, ou un firmware 2.x.
    PROVISIONING_TIME_FAILED, // La prise n'a pas pris l'heure,
    PROVISIONING_WIFI_FAILED, // ou n'a pas coupé son WiFi.
    PROVISIONING_NOT_SAVED,   // Le contrôleur n'a pas pu retenir la prise.
} provisioning_result_t;

// Ne dépend pas de l'exécution passée : en cas d'échec, on recommence tout. L'heure du contrôleur doit être connue.
provisioning_result_t provision_plug(const plug_port_t *port, const plug_address_t *address,
                                     void (*on_step)(provisioning_step_t step));

// Active ou coupe le WiFi de la prise, pour une opération rare (SRV-04).
bool switch_plug_wifi(const plug_port_t *port, const plug_address_t *address, bool enabled);
