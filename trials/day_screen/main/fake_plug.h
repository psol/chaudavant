// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une prise simulée, pour essayer l'écran sans vraie prise. Elle suit ses tâches et les étapes de exchange_request_t. Sans
// matériel : le firmware d'essai et les tests de la boucle principale s'en servent. À zéro, elle est éteinte et sans tâche.

#include <stdbool.h>

#include "exchange.h"

typedef struct {
    schedule_t schedule;
    int32_t revision;
    bool on;
    plug_source_t source; // Du dernier ordre.
    int64_t off_at;       // Fin d'une durée, sinon 0.
    int64_t utc;          // Ses tâches sont faites jusqu'à cette heure.
} fake_plug_t;

// Fait passer le temps dans la prise. À appeler avant de la lire ou de la changer.
void fake_plug_advance(fake_plug_t *plug, int64_t utc);
// Son bouton : il l'allume ou l'éteint, sans durée.
void fake_plug_press(fake_plug_t *plug);

// Vrai si l'échange va changer la prise : il doit alors demander l'accord de la boucle (étape 5).
bool fake_plug_needs_correction(fake_plug_t *plug, const exchange_request_t *request, int64_t utc);
exchange_report_t fake_plug_answer(fake_plug_t *plug, const exchange_request_t *request, int64_t utc);
