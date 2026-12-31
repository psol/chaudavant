// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'heure du contrôleur : l'horloge RTC du M5Paper la garde contrôleur éteint, le serveur de temps la
// corrige (HOR-01). Sans horloge RTC, comme sur le Metro, l'heure se perd à chaque coupure.

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "network.h"

// À appeler à chaque réveil : l'horloge interne de l'ESP32 dérive trop pendant la veille. Rend vrai si
// l'heure est connue. `bus` est le bus I2C du M5Paper, partagé avec le toucher, ou NULL sans horloge RTC.
bool controller_clock_start(i2c_master_bus_handle_t bus);

int64_t controller_clock_now(void); // En secondes depuis 1970, UTC.

// Allume le WiFi, lit le serveur, corrige l'heure du contrôleur, puis coupe le WiFi. Attend jusqu'à
// NETWORK_JOIN_MS + NETWORK_SERVER_MS. Ne pas appeler de deux tâches à la fois.
server_reading_t controller_clock_read_server(void);
