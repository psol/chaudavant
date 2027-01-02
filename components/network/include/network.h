// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le réseau WiFi de la maison, qui ne sert qu'à lire l'heure. Le contrôleur n'y ouvre aucun port (SEC-02),
// et n'y reste connecté que le temps de la lecture.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NETWORK_NAME_SIZE 33     // Avec le zéro final.
#define NETWORK_PASSWORD_SIZE 65

#define NETWORK_JOIN_MS 15000   // Attente la plus longue pour rejoindre le réseau,
#define NETWORK_SERVER_MS 10000 // puis pour la réponse du serveur.

typedef enum {
    NETWORK_OK,
    NETWORK_NOT_SET,       // Aucun réseau enregistré : le WiFi reste coupé.
    NETWORK_NOT_FOUND,
    NETWORK_REFUSED,       // Sans doute un mauvais mot de passe.
    NETWORK_NOT_JOINED,    // Autre échec de connexion.
    NETWORK_SERVER_SILENT, // Connecté, mais le serveur ne répond pas.
    NETWORK_FAILED,        // Erreur interne.
} network_result_t;

// Le résultat complet d'un essai, rendu par controller_clock_read_server().
typedef struct {
    network_result_t result;
    int64_t time;       // Heure du contrôleur après l'essai, en secondes depuis 1970, UTC.
    int64_t correction; // En secondes, ce que le serveur a ajouté à l'heure du contrôleur, si elle était connue.
} server_reading_t;

// Remplace le réseau enregistré en flash, sans chiffrement (SEC-03). Un mot de passe vide désigne un réseau
// ouvert. NVS doit être initialisé.
// Volontairement à part de l'état de l'application, qui circule entre les tâches : seul ce composant relit le mot de passe.
bool network_save(const char *name, const char *password);

// CONFIG_LWIP_SNTP_STARTUP_DELAY=n évite d'attendre jusqu'à 5 secondes, WiFi allumé.
// Règle l'heure du système. `correction_ms` reçoit ce que le serveur lui a ajouté.
network_result_t network_read_time(int64_t *correction_ms);

// La cause à noter au journal (JRN-01), ou NULL après une lecture réussie. Jamais le nom du réseau. Fonction pure.
const char *network_failure(network_result_t result);
