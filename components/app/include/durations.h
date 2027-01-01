// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les durées et les seuils de la logique, en millisecondes sauf mention contraire.

#define SECOND_MS 1000
#define MINUTE_MS (60 * SECOND_MS)

#define LOCK_DELAY_MS (2 * MINUTE_MS)      // Sans geste, l'écran se verrouille (SAI-06, HYP-08).
#define DIAL_DELAY_MS (6 * SECOND_MS)      // Réglé en tapant, le cadran se ferme sans toucher.
#define DIAL_SLIDE_DELAY_MS SECOND_MS      // Réglé sans lever le doigt, il se ferme plus vite.
#define SEND_DELAY_MS (10 * SECOND_MS)     // La temporisation avant l'envoi (SAI-03). Durée à confirmer dans #36.
#define CONFIRMATION_MS (10 * SECOND_MS)   // La coche reste affichée (AFF-17).
#define EXCHANGE_MAX_MS (2 * MINUTE_MS)    // Au-delà, l'échange est abandonné.
#define SYNC_PERIOD_MS (30 * MINUTE_MS)    // Au plus entre deux synchronisations (EXE-04).
#define MODE_DELAY_MS (30 * MINUTE_MS)     // Un mode technique sans commande finit seul (SRV-04).

#define MANUAL_ON_MINUTES 60 // « Allumer 1 h » (EXE-05).

// Provisoires : le banc les fixera dans #29. L'écart évite une alerte qui clignote (NRJ-02).
#define BATTERY_LOW 15 // En pour cent. À ce niveau, la batterie devient faible,
#define BATTERY_OK 20  // et à celui-ci elle ne l'est plus.
