// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une scène pour les tests de la logique : l'état, une horloge, et une prise qui suit le contrat de exchange.h.
// Elle remplace la boucle principale : elle donne les actions à la fonction de transition et exécute les effets.
// Tout commence le mercredi 13 janvier 2027 à 12:00, heure de Paris.
//
//     scene_init();                          // Prise conforme, contrôleur endormi.
//     scene_wake(ACTION_WOKEN_BY_WHEEL);
//     scene_answer();                        // La prise répond à l'échange.
//     scene_touch_slot(OBJECTIF);
//     scene_wait(SEND_DELAY_MS);
//     TEST_ASSERT_TRUE(scene.effects.start_exchange);

#include <stdbool.h>

#include "app_state.h"
#include "derived.h"
#include "durations.h"
#include "transition.h"
#include "view.h"

#define AT(hour, minute) ((hour) * 60 + (minute))

// Les plages de la scène.
enum {
    TIGRE,    // 9:00–11:00, tous les jours.
    MUSIQUE,  // 18:00–19:00, tous les jours.
    OBJECTIF, // 11:30–14:00, aucun jour : la choisir aujourd'hui allume la prise.
    LONG,     // 15:00–16:00, aucun jour.
};

typedef struct {
    schedule_t schedule;
    bool on;
    plug_source_t source;
    int32_t revision;
    int64_t off_at; // Fin d'une durée, sinon 0.
    bool ignores_sending; // Panne : elle accepte un envoi, mais ses tâches ne changent pas.
} scene_plug_t;

typedef struct {
    app_state_t state;
    effects_t effects; // Ceux de la dernière action.
    instant_t now;
    scene_plug_t plug;
    bool pending;      // Un échange attend sa réponse.
    exchange_request_t request;
    // Les boîtes aux lettres : ce que lit la boucle principale.
    exchange_report_t report;
    slot_request_t slot_request;
    bool name_is_wide;
    int exchanges;     // Nombre d'échanges lancés.
    app_saved_t flash;
    // Heure perdue : ce qui manque à celle du contrôleur, jusqu'à la réponse du serveur. Sinon 0.
    int64_t clock_lost;
    // Appelé après chaque action, s'il existe, avec l'état d'avant.
    void (*check)(const app_state_t *old, action_type_t type);
} scene_t;

extern scene_t scene;

void scene_init(void);
// Le même démarrage, avec ce qui est en flash.
void scene_wake(action_type_t cause);

void scene_do(action_t action);
void scene_do_type(action_type_t type);
void scene_touch_slot(int slot);
void scene_touch_hour(int slot, bool end);
void scene_turn_dial(int minute); // Un appui sur le cadran, qui montre alors cette heure.
void scene_touch_day(int day);
void scene_touch_button(button_t button); // Sur un écran à jour.
slot_result_t scene_request(action_type_t type, slot_request_t request);

// Avance le temps. À chaque échéance annoncée, la fonction de transition reçoit ACTION_TIME.
void scene_wait(int64_t ms);
void scene_wait_until(int hour, int minute);
// Change l'heure sans que le compteur bouge, comme le serveur de temps.
void scene_shift_clock(int64_t seconds);

// La prise obéit à l'échange en cours, puis il se termine.
void scene_answer(void);
void scene_fail(bool server);
void scene_press_plug_button(void);

view_t scene_view(void);
