// SPDX-License-Identifier: MPL-2.0
#pragma once

// L'état d'application : tout ce que le contrôleur retient, une structure par domaine. Seule la fonction de
// transition le modifie. Ce qui s'en déduit est dans derived.h. Voir specs/state_machine.md.

#include <stdbool.h>
#include <stdint.h>

#include "action.h"
#include "clock_check.h"
#include "exchange.h"
#include "history.h"
#include "plug_record.h"
#include "program.h"

// Deux temps : l'heure, que le serveur peut corriger d'un coup, et un compteur qui ne recule jamais. Une durée se
// mesure avec le compteur.
typedef struct {
    int64_t utc; // Secondes depuis 1970. Sans valeur si l'heure est inconnue.
    int64_t ms;  // Depuis le démarrage.
} instant_t;

#define DAY_AUTOMATIC (-1)

typedef struct {
    bool unlocked;
    bool finger;        // Le doigt est posé.
    int64_t gesture_ms; // Dernier geste.
} screen_state_t;

typedef struct {
    bool provisioned;    // Une prise est mise en service,
    plug_address_t address; // et voici son adresse.
    bool reached;        // Résultat du dernier essai.
    int64_t contact_utc; // Dernier contact, 0 si jamais.
    int64_t tried_ms;    // Début du dernier essai.
    bool has_report;     // Faux tant que la prise n'a pas été lue depuis le démarrage.
    int64_t report_utc;
    plug_report_t report;
    unsigned causes;     // Celles de plug_check au moment du rapport.
    plug_record_t record;
    program_t accepted;  // Le programme pris en compte par le dernier échange réussi.
    order_t order;       // Commande manuelle notée pendant un échange.
    int64_t wifi_until;  // Le WiFi de la prise est actif, au plus jusqu'à cette heure. Sinon 0.
} plug_state_t;

typedef enum {
    EXCHANGE_NONE,
    EXCHANGE_WAITING, // La temporisation.
    EXCHANGE_RUNNING,
    EXCHANGE_CONFIRMED,
} exchange_phase_t;

// Ce qu'a fait un échange réussi.
typedef enum {
    CONFIRMED_ANSWER, // Rien à changer : la prise répond.
    CONFIRMED_SAVED,
    CONFIRMED_ON,
    CONFIRMED_OFF,
} confirmation_t;

typedef struct {
    exchange_phase_t phase;
    uint32_t number;    // Celui du dernier échange lancé.
    int64_t until_ms;   // Fin de l'attente, de la confirmation, ou de la patience pendant l'échange.
    // En cours.
    bool at_wake_up;    // C'est l'échange du réveil par l'utilisateur.
    bool by_gesture;    // Un geste l'a demandé.
    bool correcting;    // Il corrige la prise.
    bool ask_server, correct_unexplained; // Comme dans exchange_request_t.
    order_t order;
    program_t program;  // Une copie : l'utilisateur peut changer le programme entre-temps.
    // Confirmé.
    confirmation_t confirmation;
} exchange_state_t;

typedef struct {
    int8_t charge; // En pour cent.
    bool low;
} battery_state_t;

typedef enum {
    CONTROL_NONE,
    CONTROL_DIAL,
    CONTROL_SHEET,
} control_kind_t;

typedef struct {
    control_kind_t kind;
    // Le cadran. La plage ne change dans le programme qu'à sa fermeture.
    int8_t slot;
    bool end;         // Règle l'heure de fin.
    span_t initial, span;
    bool opening;     // Le doigt qui a ouvert le cadran est encore posé.
    bool slid;        // Ce doigt a réglé l'heure, et aucun autre depuis.
    int64_t until_ms; // Fermeture, si le doigt n'est pas posé.
} control_state_t;

// Les problèmes qu'on peut ignorer. L'ordre des bits est celui de leur priorité.
enum {
    PROBLEM_BATTERY = 1 << 0,
    PROBLEM_UNEXPLAINED = 1 << 1,
    PROBLEM_CLOCK = 1 << 2,
};

typedef struct {
    unsigned announced; // Problèmes annoncés,
    unsigned ignored;   // et ceux que l'utilisateur a ignorés.
    bool effect;        // Un effet immédiat est à annoncer (SAI-11).
} alert_state_t;

typedef struct {
    technical_mode_t kind;
    int64_t command_ms; // Dernière commande. Pour le WiFi de la prise, son activation.
} mode_state_t;

typedef struct {
    instant_t now;
    clock_record_t clock;
    screen_state_t screen;
    int chosen_day; // 0 pour aujourd'hui, ou DAY_AUTOMATIC.
    plug_state_t plug;
    exchange_state_t exchange;
    battery_state_t battery;
    program_t program;
    history_t history;
    control_state_t control;
    alert_state_t alerts;
    mode_state_t mode;
    bool settings_lost; // La flash était illisible. Jusqu'à la mise en service d'une prise : rien ne part avant (AFF-04).
    bool save_failed;  // Un enregistrement en flash est à recommencer,
    bool save_retried; // et l'a déjà été.
} app_state_t;

// Ce qui est enregistré en flash (ticket #19). Des zéros la première fois : app_state_start() crée alors les plages d'exemple.
typedef struct {
    program_t program, accepted;
    plug_record_t record;
    unsigned causes;
    bool provisioned;
    plug_address_t address;
    bool settings_lost;
    bool reached;
    int64_t contact_utc;
    int64_t wifi_until;
    bool battery_low;
    int64_t verified_at, tried_at; // De clock_record_t.
} app_saved_t;

app_saved_t app_saved(const app_state_t *state);

// Ce que doit faire l'échange qui commence. À appeler juste après la transition qui le demande.
exchange_request_t app_exchange_request(const app_state_t *state);

// L'état au démarrage, avant l'action de réveil : écran verrouillé, aucun échange. La boucle lui donne ensuite
// ACTION_WOKEN_BY_WHEEL ou ACTION_WOKEN_BY_CLOCK. `clock_known` et `charge` se lisent sur le matériel.
app_state_t app_state_start(const app_saved_t *saved, instant_t now, bool clock_known, int charge);

// Vrai si la batterie est faible à cette charge, selon qu'elle l'était déjà (NRJ-02).
bool battery_is_low(bool was_low, int charge);
