// SPDX-License-Identifier: MPL-2.0
#pragma once

// La vue : ce que l'écran doit montrer, calculé d'après l'état. Le dessin choisit une image ou un mot selon ces
// valeurs, sans autre condition. Fonction pure. L'ordre de priorité vient de specs/screen_design.md.

#include <stdbool.h>
#include <stdint.h>

#include "app_state.h"

typedef enum {
    CENTER_NOTHING, // Le cadran cache le centre.
    CENTER_HOUR,
    CENTER_HOUR_UNVERIFIED,
    CENTER_PLUG_WAITING, // La prise avec trois points : un changement attend.
    CENTER_PLUG_SYNCING, // Avec deux flèches qui tournent.
    CENTER_PLUG_CHECKED,
    CENTER_PROBLEM,      // Le chat « Problème ».
    CENTER_LOGO,
} center_t;

typedef enum {
    CENTER_TEXT_NONE,
    CENTER_TEXT_MODIFIED,
    CENTER_TEXT_SYNCING,
    CENTER_TEXT_SAVED,
    CENTER_TEXT_ANSWERS, // « La prise répond »
    CENTER_TEXT_PLUG_ON,
    CENTER_TEXT_PLUG_OFF,
    CENTER_TEXT_BATTERY,
    CENTER_TEXT_UNEXPLAINED,
    CENTER_TEXT_UNVERIFIED, // Avec `since`.
} center_text_t;

typedef enum {
    BAND_NONE,
    BAND_NO_TIME,
    BAND_LOST, // Réglages perdus.
    BAND_NO_PLUG,
    BAND_UNREACHABLE, // Avec `since`.
    BAND_TURNS_ON,
    BAND_TURNS_OFF,
    BAND_BATTERY,
    BAND_UNEXPLAINED,
    BAND_UNVERIFIED,  // Avec `since`.
} band_t;

typedef enum {
    PLUG_LINE_SYNCING,
    PLUG_LINE_NO_TIME,
    PLUG_LINE_NO_PLUG,
    PLUG_LINE_UNREACHABLE,
    PLUG_LINE_TURNS_ON,
    PLUG_LINE_TURNS_OFF,
    PLUG_LINE_ON,
    PLUG_LINE_ON_BY_HAND,
    PLUG_LINE_OFF_BY_HAND,
    PLUG_LINE_OFF,
} plug_line_t;

typedef struct {
    bool unlocked;
    center_t center;
    center_text_t center_text;
    band_t band;
    button_t band_button;
    int64_t since; // En UTC. Dernier contact avec la prise ou dernière lecture du serveur, 0 si jamais.
    int minute;    // L'heure à afficher, en minutes depuis 0:00.

    bool slots_react;  // Les plages réagissent au toucher.
    int shown_day;
    program_t program; // Sans l'heure en cours de réglage : elle n'y entre qu'à la fermeture du cadran.
    int order[SLOT_MAX]; // Ordre des plages (AFF-09).

    control_kind_t control;
    // La feuille. Un bouton sans effet est grisé.
    change_t undo, redo;
    bool can_undo, can_redo;
    plug_line_t plug_line;
    button_t plug_button;

    int charge;
    bool battery_low;
} view_t;

view_t app_view(const app_state_t *state);

// Vrai si les deux vues donnent la même image, sauf peut-être l'heure. Champ par champ : comparer la mémoire brute lirait
// aussi les octets de remplissage.
bool view_equal_except_minute(const view_t *a, const view_t *b);
// Vrai si les deux vues donnent la même image. L'heure ne compte que si elle s'affiche.
bool view_equal(const view_t *a, const view_t *b);
