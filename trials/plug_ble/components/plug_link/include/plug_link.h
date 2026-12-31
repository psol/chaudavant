// SPDX-License-Identifier: MPL-2.0
#pragma once

// Liaison Bluetooth avec la prise : connexion, appairage et messages JSON-RPC de Shelly.
// Le code se limite au BLE 4.2, pour servir au Metro comme au M5Paper.
//
// Les fonctions attendent la fin de l'opération. On les appelle depuis une seule tâche.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef struct {
    uint8_t type;      // Type d'adresse au sens de NimBLE : 0 publique, 1 aléatoire.
    uint8_t value[6];  // Octet de poids faible en premier, comme NimBLE.
} plug_address_t;

typedef struct {
    plug_address_t address;
    int8_t rssi;
    char name[32];
    bool has_flags;    // Les indicateurs de Shelly sont présents dans l'annonce.
    uint16_t flags;
} plug_advert_t;

// Bit des indicateurs de Shelly : la prise a fermé son pilotage en Bluetooth.
#define PLUG_FLAG_LOCKED (1u << 5)

typedef enum {
    PLUG_LINK_OPEN,      // Sans chiffrement, comme pendant la mise en service.
    PLUG_LINK_PAIRED,    // Chiffré avec l'appairage enregistré, ou appairage s'il n'existe pas.
    PLUG_LINK_STRANGER,  // Sans chiffrement et sous une autre adresse, pour vérifier qu'il est refusé.
} plug_link_mode_t;

// Première erreur depuis la dernière connexion demandée, pour le diagnostic.
typedef struct {
    char step;              // c : connexion, s : chiffrement, d : découverte, e : envoi, r : réponse,
                            // a : pilotage absent.
    int status;             // Code de NimBLE, 0 sans erreur. Pour « a », nombre de services présents,
                            // plus 0x100 si la liaison est chiffrée.
    int disconnect_reason;  // Code de la dernière déconnexion, 0 si aucune.
} plug_failure_t;

typedef void (*plug_advert_cb_t)(const plug_advert_t *advert);

esp_err_t plug_link_init(void);

// Appelle on_advert pour chaque annonce d'un appareil Shelly, répétitions comprises.
esp_err_t plug_link_scan(uint32_t duration_ms, plug_advert_cb_t on_advert);

// ESP_ERR_TIMEOUT : la prise ne répond pas.
// ESP_ERR_NOT_FOUND : connexion établie, mais le service de pilotage est absent.
// ESP_ERR_NOT_ALLOWED : le chiffrement ou l'appairage est refusé.
esp_err_t plug_link_connect(const plug_address_t *address, plug_link_mode_t mode);

// Chiffre la connexion en cours, en s'appairant si besoin. fresh ignore l'appairage enregistré.
esp_err_t plug_link_secure(bool fresh);

void plug_link_disconnect(void);
bool plug_link_is_connected(void);
plug_failure_t plug_link_failure(void);

// Envoie une requête et attend sa réponse JSON complète, terminée par un zéro.
// params est un objet JSON, ou NULL. ESP_ERR_NOT_ALLOWED : la prise exige l'appairage.
esp_err_t plug_link_call(const char *method, const char *params, char *response, size_t size);

// Efface les appairages enregistrés dans le contrôleur, pas ceux de la prise.
esp_err_t plug_link_forget(void);
int plug_link_bond_count(void);
