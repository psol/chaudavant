// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce qui se note au journal (JRN-01), et la ligne CSV qui en résulte. Fonctions pures.
// La même ligne va sur la carte microSD et dans la mémoire du contrôleur (JRN-03).

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "plug_check.h"
#include "plug_record.h"
#include "program.h"

// Taille d'une ligne au plus, fin de ligne et zéro final compris. Presque toutes font moins de 500 octets.
// Le pire cas, une prise remplie de 20 tâches étrangères, est essayé dans test_journal.c.
#define JOURNAL_LINE_SIZE 3000

#define JOURNAL_BATTERY_UNKNOWN (-1)
#define JOURNAL_TEMPERATURE_UNKNOWN INT16_MIN

typedef enum {
    JOURNAL_WAKE_UP,     // Réveil périodique.
    JOURNAL_SYNC,        // La prise a été relue et comparée.
    JOURNAL_UNREACHABLE, // La prise n'a pas répondu.
    JOURNAL_SENDING,     // Une journée envoyée à la prise.
    JOURNAL_ORDER,       // Un ordre envoyé à la sortie de la prise.
    JOURNAL_CLOCK,       // Une horloge corrigée.
    JOURNAL_RESTART,     // Le firmware a redémarré à cause d'une erreur.
    JOURNAL_ERROR,       // Toute autre erreur.
} journal_kind_t;

typedef enum {
    RESTART_CRASH,
    RESTART_WATCHDOG,
    RESTART_LOW_VOLTAGE,
} restart_t;

typedef struct {
    journal_kind_t kind;
    int64_t utc;         // Heure du contrôleur, après la correction pour JOURNAL_CLOCK.
    int16_t temperature; // En dixièmes de degré.
    int8_t battery;      // En pour cent.
    union {
        // Exactement ce qu'a reçu plug_check, et ce qu'il a répondu.
        struct {
            const program_t *program;
            const plug_record_t *record;
            const plug_report_t *report;
            unsigned causes;
        } sync;
        struct {
            int64_t since; // Première tentative sans réponse (AFF-04).
        } unreachable;
        struct {
            const program_t *program;
            int day;          // 0 pour aujourd'hui, 1 pour demain.
            int32_t revision; // Compteur relu dans la prise, si l'envoi a réussi.
            bool confirmed;   // La relecture est conforme.
        } sending;
        struct {
            bool on;
            int minutes; // Durée de l'allumage.
            bool confirmed;
        } order;
        struct {
            bool plug;        // L'horloge de la prise, sinon celle du contrôleur.
            bool from_server; // D'après le serveur de temps, sinon d'après le contrôleur.
            bool had_time;    // Faux si l'horloge corrigée n'avait plus d'heure.
            int64_t shift;    // Secondes ajoutées, si `had_time`.
        } clock;
        restart_t restart;
        // Un texte fixe du code. Jamais un nom de réseau ni un mot de passe (SEC-03).
        const char *error;
    };
} journal_event_t;

// Les titres des colonnes, fin de ligne comprise.
extern const char JOURNAL_HEADER[];

// Vrai pour un incident (JRN-03) : une différence imprévue, une prise inaccessible, un redémarrage après une
// erreur. Sa ligne porte « oui » dans la colonne « Incident ».
bool event_is_incident(const journal_event_t *event);

// Écrit la ligne CSV, fin de ligne comprise, et rend sa longueur.
size_t journal_line(const journal_event_t *event, char line[JOURNAL_LINE_SIZE]);

// Vrai si une ligne déjà écrite est celle d'un incident.
bool journal_line_is_incident(const char *line);
