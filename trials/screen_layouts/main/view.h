// SPDX-License-Identifier: MPL-2.0
#pragma once

// Dessin de l'écran à partir de l'état. Chaque dessin note aussi les zones à toucher.

#include "epd.h"
#include "gesture.h"
#include "paint.h"
#include "plan.h"

typedef enum { CONTROL_DIAL, CONTROL_CURVE } control_t;
typedef enum { CHOICE_AROUND, CHOICE_BELOW, CHOICE_WORDS } choice_t;
typedef enum { SYNC_DONE, SYNC_WAITING, SYNC_SENDING, SYNC_FAILED } sync_t;
typedef enum { CONFIRM_NONE, CONFIRM_SAVED, CONFIRM_ANSWERS, CONFIRM_ON, CONFIRM_OFF } confirm_t;
typedef enum { PLUG_ANSWERS, PLUG_UNREACHABLE, PLUG_SWITCHED } plug_t;
// Ce que le bandeau propose de faire, au réveil.
typedef enum { NOTICE_NONE, NOTICE_PLUG, NOTICE_BUTTON, NOTICE_BATTERY, NOTICE_TIME } notice_t;

// Réglages de l'essai, changés dans la page de la molette.
typedef struct {
    int control;       // control_t
    int choice;        // choice_t : noms de part et d'autre de l'anneau, dessous, ou mots soulignés.
    int slot_count;    // Nombre de plages, de 3 à MAX_SLOTS.
    int slot_set;      // Plages de départ : séparées, ou qui se chevauchent.
    int delay_s;       // Temporisation avant l'envoi à la prise.
    int today;         // 1 : on peut agir sur aujourd'hui.
    int clock;         // Heure simulée, en minutes.
    int plug;          // plug_t : répond, inaccessible, ou commandée à son bouton (AFF-13).
    int time_checked;  // 0 : heure non vérifiée depuis 24 heures (AFF-04).
    int battery;       // Charge de la batterie, en %.
} trial_t;

#define OPTION_COUNT 10
#define LOW_BATTERY 10  // En %. Valeur d'essai, le vrai seuil sera mesuré au banc (NRJ-02).

typedef struct {
    trial_t trial;
    bool in_menu;
    bool asleep;     // Au repos, le logo remplace l'heure (AFF-05).

    plan_t plan;     // Ce que l'utilisateur a choisi.
    plan_t applied;  // Ce que la prise contient, après relecture (AFF-03).
    int undo_count;
    int day;         // Jour affiché.
    int slot;        // Plage touchée en dernier.

    sync_t sync;
    bool only_reads;    // Rien à envoyer : on relit la prise, pour confirmer qu'elle répond.
    confirm_t confirm;  // Confirmation au centre de l'anneau (AFF-12).
    bool plug_on;       // État de la prise, si son bouton l'a changé.
    notice_t notice;    // Situation que montre le bandeau, avec une action (AFF-08).
    bool trying;        // L'action du bandeau est en cours.

    char message[96];  // Vide : pas de bandeau en bas (AFF-08).
    bool can_undo;     // Le bandeau propose d'annuler.

    // Réglage d'une heure en cours.
    bool editing;
    bool editing_end;
    int before, value;
    bool dial_open;
    rings_t rings;
} view_t;

typedef enum {
    TARGET_NONE,
    TARGET_TOGGLE,  // Plage `slot`, le jour `day`.
    TARGET_START,
    TARGET_END,
    TARGET_UNDO,
    TARGET_ACT,     // Bouton d'une situation : réessayer, éteindre ou rallumer.
    TARGET_BAND,    // Le bandeau, à côté de son bouton.
    TARGET_DAY,
    TARGET_OPTION,  // `slot` est le numéro du réglage.
    TARGET_RESET,
} target_kind_t;

// Morceau d'anneau, autour du centre de l'anneau. Les angles partent du bas, en radians, positifs vers la
// droite. Avec `above`, ils partent du haut.
typedef struct {
    float inner, outer, from, to;
    bool above;
} sector_t;

typedef struct {
    target_kind_t kind;
    epd_rect_t rect;
    bool is_sector;  // La zone est `sector`, et non `rect`.
    sector_t sector;
    int day, slot;
} target_t;

#define DIAL_RADIUS 228

extern const char *const slot_names[MAX_SLOTS];
extern const char *const day_names[DAY_COUNT];

// Compose toute la page en mémoire.
void view_compose(const view_t *view);
target_t view_find_target(int x, int y);
// Zone où le cadran peut s'ouvrir sans cacher l'heure réglée, écrite au centre de l'anneau.
epd_rect_t view_content(const view_t *view);

// Le plan tel qu'il est affiché, avec l'heure en cours de réglage.
plan_t view_shown_plan(const view_t *view);
void view_format_time(char *text, int size, int minutes);
