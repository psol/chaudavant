// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une action : ce qui peut changer l'état, qu'elle vienne de la saisie, de l'horloge, de la prise ou de l'écran.

#include <stdbool.h>
#include <stdint.h>

// Comment la file traite l'action.
typedef enum {
    ACTION_SINGLE,   // Appui, horloge, prise : toujours gardée, livrée dans l'ordre et sans attendre.
    ACTION_REPEATED, // Pas d'un geste répétitif, molette tenue ou glissé : livrée au rythme de l'écran.
    ACTION_RELEASED, // L'utilisateur relâche : abandonne la répétition en attente.
    ACTION_DRAWN,    // Dessin terminé : l'écran montre l'image.
} action_role_t;

// Ce qui est arrivé. Les tables qui disent ce que cela change sont dans specs/state_machine.md.
// Un toucher nomme ce que l'utilisateur a touché sur l'écran qu'il voyait, pas ce qui en résulte.
typedef enum {
    // Toucher.
    ACTION_SLOT,      // Nom d'une plage : `slot`.
    ACTION_HOUR,      // Heure d'une plage : `slot`, `end`.
    ACTION_DIAL,      // Cadran, touché ou glissé : `minute`.
    ACTION_DAY,       // Jour du semainier : `day`.
    ACTION_BUTTON,    // `button`.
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
    ACTION_SAVE_FAILED,
    // Console.
    ACTION_SLOT_ADDED,   // La demande suit un autre chemin, comme pour les deux suivantes : transition_input_t.
    ACTION_SLOT_RENAMED,
    ACTION_SLOT_REMOVED,
    ACTION_MODE_STARTED, // `mode`. Répétée dans le même mode, elle dit que la console sert encore.
    ACTION_MODE_ENDED,
    ACTION_PLUG_PROVISIONED,
    ACTION_TYPE_COUNT, // Nombre de types que reçoit la fonction de transition.
    // Un point touché, tel que le donne le pilote : `x`, `y`. La boucle principale le remplace par l'une des actions du
    // toucher, d'après l'écran que l'utilisateur voyait.
    ACTION_TOUCH,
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
    MODE_SLOTS,        // Saisie des plages.
    MODE_PROVISIONING, // Mise en service d'une prise.
    MODE_PLUG_WIFI,    // Le WiFi de la prise est actif.
} technical_mode_t;

typedef struct {
    action_role_t role;
    action_type_t type;
    // Les données de l'action, selon son type. La file ne les lit pas.
    union {
        int32_t value; // Pour un essai de la file seule.
        struct {
            int16_t x, y; // En pixels, dans le sens de l'écran.
        };
        struct {
            int8_t slot;
            bool end; // L'heure de fin, sinon celle de début.
        };
        // L'heure visée et non un écart : une répétition abandonnée ne fausse pas la suivante.
        int16_t minute; // MINUTE_NONE au centre du cadran, qui ne règle rien.
        int8_t day;     // 0 pour aujourd'hui.
        int8_t charge;  // En pour cent.
        button_t button;
        technical_mode_t mode;
        struct {
            uint32_t number;
            bool server; // Échec du serveur de temps : la prise n'a pas été essayée.
        } exchange;
    };
} action_t;

#define MINUTE_NONE (-1)

// La file garde une copie : l'émetteur peut être une autre tâche, et sa variable n'existe plus à la lecture. Une action
// reste donc petite, et ne porte jamais d'adresse. Des données plus grandes passent par une boîte aux lettres, qui les
// copie, et l'action dit seulement qu'elles y sont. Voir specs/design.md.
_Static_assert(sizeof(action_t) <= 16, "Une action est copiée : elle doit rester petite");
