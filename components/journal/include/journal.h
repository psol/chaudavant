// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le journal, écrit à la fois dans la mémoire du contrôleur (JRN-03) et sur la carte microSD s'il y en a une
// (JRN-01). Toutes les fonctions s'appellent depuis la même tâche, celle de la boucle principale. Les autres tâches lui
// envoient leurs événements par une file, voir specs/design.md. Sur le M5Paper, la carte microSD et l'écran partagent
// le bus SPI : ne pas les appeler pendant un échange avec l'écran.

#include <stdbool.h>
#include <stdio.h>

#include "driver/gpio.h"
#include "driver/spi_common.h"
#include "journal_event.h"

// Partition LittleFS réservée au journal. Sa taille dit combien de jours on garde : specs/design.md.
#define JOURNAL_PARTITION "journal"

// Prépare le journal. Le bus SPI est déjà initialisé, et local_time_set_zone() déjà appelée.
void journal_init(spi_host_device_t host, gpio_num_t card_select);

// Note l'événement. Si une écriture échoue, le produit continue. Une carte absente est cherchée de nouveau une
// minute plus tard.
void journal_add(const journal_event_t *event);

// À appeler avant d'éteindre le contrôleur ou de le mettre en veille.
void journal_close(void);

// Vrai si le firmware vient de redémarrer à cause d'une erreur. L'appelant note alors JOURNAL_RESTART,
// une fois l'heure connue.
bool journal_restarted_after_error(restart_t *restart);

// Écrit ce que garde le contrôleur, sans la carte : toutes les lignes, ou seulement les incidents.
void journal_print_kept(FILE *output, bool incidents_only);
