// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce que se disent l'état et les autres tâches quand une action ne suffit pas : l'échange avec la prise et la console.

#include <stdbool.h>
#include <stdint.h>

#include "action.h"
#include "clock_check.h"
#include "plug_record.h"
#include "program.h"

// Une commande manuelle (EXE-05).
typedef enum {
    ORDER_NONE,
    ORDER_ON, // Pendant une plage, jusqu'à la fin de l'allumage prévu. Sinon MANUAL_ON_MINUTES.
    ORDER_OFF,
} order_t;

// Ce que doit faire un échange. C'est une copie : l'utilisateur peut changer le programme entre-temps.
//
//     1. lire le serveur de temps si `ask_server`. Heure inconnue et serveur muet : échec, sans contacter la prise ;
//     2. s'arrêter là si `plug` est faux ;
//     3. couper le WiFi de la prise si `cut_wifi` ;
//     4. lire la prise et la comparer (plug_check, plug_time_action) ;
//     5. s'il y a quelque chose à changer, déposer ACTION_CORRECTION_STARTED et attendre l'effet `correct`
//        qui porte ce numéro ;
//     6. corriger, exécuter `order`, relire. Relecture non conforme : un second envoi complet, une fois ;
//     7. mettre le rapport dans la boîte aux lettres, puis déposer ACTION_EXCHANGE_DONE.
typedef struct {
    uint32_t number; // À rendre dans chaque action.
    bool ask_server;
    bool plug;       // Faux si aucune prise n'est mise en service.
    plug_address_t address; // Celle de cette prise.
    bool cut_wifi;
    // L'utilisateur a changé le programme, ou touché « Réessayer » pour un état inexpliqué : renvoyer la
    // programmation et mettre la sortie dans l'état prévu même sans cause connue (EXE-06). Un geste reste respecté.
    bool correct_unexplained;
    order_t order;
    program_t program;
    // Le programme avant les changements : dit si l'état prévu a changé (SAI-11). Si la date change avant la
    // comparaison (heure inconnue au départ, minuit), l'échange décale `program` et `accepted` ensemble avec
    // program_set_today. En décaler un seul ferait croire à un changement, et effacerait un geste.
    program_t accepted;
    plug_record_t record;
    clock_record_t clock;
} exchange_request_t;

typedef enum {
    OUTPUT_UNTOUCHED, // Aucun ordre à la sortie.
    OUTPUT_PLANNED,   // Un ordre qui suit le programme.
    OUTPUT_MANUAL,    // La commande manuelle.
} output_order_t;

typedef struct {
    uint32_t number;
    // Le reste n'a de sens que si une prise était demandée.
    int64_t utc;        // Heure du contrôleur au moment de la dernière lecture.
    plug_report_t plug; // La dernière lecture.
    bool sent;          // Une programmation a été envoyée,
    int sent_day;       // celle de ce jour : 0 pour aujourd'hui, 1 pour demain,
    int32_t sent_today; // quand « aujourd'hui » était cette date. Elle a pu changer pendant l'échange.
    bool time_set;      // L'heure de la prise a été réglée.
    bool switched;      // L'échange a allumé ou éteint la sortie.
    output_order_t output;
} exchange_report_t;

// Une demande de la console sur une plage. Retirer n'utilise que `slot`, ajouter que les deux autres.
typedef struct {
    int slot;
    char name[SLOT_NAME_SIZE];
    span_t span;
} slot_request_t;
