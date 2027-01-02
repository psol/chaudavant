// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une action : ce qui peut changer l'état, qu'elle vienne de la saisie, de l'horloge, de la prise ou de l'écran.

#include <stdbool.h>
#include <stdint.h>

// Ce qui est arrivé. Les tables qui disent ce que cela change sont dans specs/state_machine.md.
// Un toucher nomme ce que l'utilisateur a touché sur l'écran qu'il voyait, pas ce qui en résulte.
typedef enum {
    // Toucher.
    ACTION_SLOT,      // Nom d'une plage : `slot`.
    ACTION_HOUR,      // Heure d'une plage : `slot`, `end`.
    ACTION_DIAL,      // Cadran. L'heure visée n'est pas encore affichée : voir ACTION_DIAL_SHOWN.
    ACTION_DAY,       // Jour du semainier : `day`.
    ACTION_BUTTON,    // `button`, `change`.
    ACTION_ELSEWHERE, // Rien de tout cela.
    ACTION_LIFT,      // Doigt levé.
    // Molette.
    ACTION_WHEEL_UP,
    ACTION_WHEEL_DOWN,
    // Horloge : une échéance est arrivée, ou une minute est passée.
    ACTION_TIME,
    // Serveur de temps. L'heure donnée à la fonction de transition est déjà corrigée.
    ACTION_SERVER_READ,
    ACTION_SERVER_SILENT,
    // Échange avec la prise.
    ACTION_CORRECTION_STARTED, // `exchange.number`.
    ACTION_EXCHANGE_DONE,      // `exchange.number`. Le rapport suit un autre chemin, voir transition_input_t.
    ACTION_EXCHANGE_FAILED,    // `exchange`.
    // Contrôleur.
    ACTION_WOKEN_BY_WHEEL,
    ACTION_WOKEN_BY_CLOCK,
    ACTION_BATTERY, // `charge`.
    ACTION_SCREEN_DRAWN,
    ACTION_DIAL_SHOWN, // Le cadran va montrer cette heure : `minute`. Elle est retenue, même si le doigt se lève (SAI-02).
    ACTION_SAVE_FAILED,
    // Console.
    ACTION_SLOT_ADDED,   // La demande suit un autre chemin, comme pour les deux suivantes : transition_input_t.
    ACTION_SLOT_RENAMED,
    ACTION_SLOT_REMOVED,
    ACTION_MODE_STARTED, // `mode`. Répétée dans le même mode, elle dit que la console sert encore.
    ACTION_MODE_ENDED,
    ACTION_PLUG_PROVISIONED, // `plug`.
    ACTION_TYPE_COUNT, // Nombre de types que reçoit la fonction de transition.
    // Ce que donne le pilote du toucher : `point`. La boucle principale garde ces deux types pour elle.
    ACTION_TOUCH, // Le doigt se pose. Elle le remplace par l'une des actions du toucher, d'après l'écran affiché.
    ACTION_MOVE,  // Le doigt est encore posé, au même endroit ou ailleurs. Seul le cadran s'en sert.
} action_type_t;

typedef enum {
    BUTTON_NONE,
    BUTTON_UNDO,
    BUTTON_REDO,
    BUTTON_TURN_ON,      // « Allumer 1 h »
    BUTTON_TURN_OFF,     // « Éteindre »
    BUTTON_TURN_BACK_ON, // « Rallumer »
    BUTTON_RETRY,
    BUTTON_LOCK,
    BUTTON_COUNT,
} button_t;

// Les modes techniques. En v1, ils passent par la console.
typedef enum {
    MODE_NONE,
    MODE_ENTRY,        // Saisie : les plages, ou le réseau WiFi du contrôleur.
    MODE_PROVISIONING, // Mise en service d'une prise.
    MODE_PLUG_WIFI,    // Le WiFi de la prise est actif.
} technical_mode_t;

// L'adresse Bluetooth d'une prise.
typedef struct {
    uint8_t type;     // Au sens de NimBLE : 0 publique, 1 aléatoire.
    uint8_t value[6]; // Octet de poids faible en premier, comme NimBLE.
} plug_address_t;

typedef struct {
    action_type_t type;
    // Les données de l'action, selon son type. La file ne les lit pas.
    union {
        int32_t value; // Pour un essai de la file seule.
        struct {
            int16_t x, y; // En pixels, dans le sens de l'écran.
            uint32_t ms;  // L'heure de la mesure, pour connaître la vitesse du doigt. Seuls les écarts comptent.
        } point;
        struct {
            int8_t slot;
            bool end; // L'heure de fin, sinon celle de début.
        };
        int16_t minute;
        int8_t day;     // 0 pour aujourd'hui.
        int8_t charge;  // En pour cent.
        struct {
            button_t button;
            uint32_t change; // Pour « Annuler » et « Rétablir » : le numéro de l'action que l'écran nommait.
        };
        technical_mode_t mode;
        plug_address_t plug;
        struct {
            uint32_t number;
            bool server; // Échec du serveur de temps : la prise n'a pas été essayée.
        } exchange;
    };
} action_t;

// La file garde une copie : l'émetteur peut être une autre tâche, et sa variable n'existe plus à la lecture. Une action
// reste donc petite, et ne porte jamais d'adresse. Des données plus grandes passent par une boîte aux lettres, qui les
// copie, et l'action dit seulement qu'elles y sont. Voir specs/design.md.
_Static_assert(sizeof(action_t) <= 16, "Une action est copiée : elle doit rester petite");
