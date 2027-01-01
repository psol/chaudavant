// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une prise qui obéit toujours, pour essayer l'écran sans vraie prise. Elle suit les étapes de exchange_request_t. Sans
// matériel : le firmware d'essai et les tests de la boucle principale s'en servent.

#include <stdbool.h>

#include "exchange.h"

typedef struct {
    schedule_t schedule;
    int32_t revision;
    bool on;
} fake_plug_t;

// Vrai si l'échange va changer la prise : il doit alors demander l'accord de la boucle (étape 5).
bool fake_plug_needs_correction(const fake_plug_t *plug, const exchange_request_t *request, int64_t utc);
exchange_report_t fake_plug_answer(fake_plug_t *plug, const exchange_request_t *request, int64_t utc);
