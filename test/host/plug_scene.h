// SPDX-License-Identifier: MPL-2.0
#pragma once

// Une scène pour les tests des échanges : la vraie logique du contrôleur et le vrai échange, avec une ou deux prises simulées. Elle
// remplace la boucle principale et le Bluetooth. Le temps est commun : il avance aussi pendant un échange.
// Tout commence le mercredi 13 janvier 2027 à 8:00, heure de Paris.
//
//     plug_scene_init();         // Prise en service et conforme, contrôleur éveillé, écran verrouillé.
//     plug_scene_go_to(9, 15);   // La prise et le contrôleur vivent jusque-là, synchronisations comprises.
//     plug_scene_order(BUTTON_TURN_OFF);
//     TEST_ASSERT_FALSE(sim_plug_is_on(&plug_scene.plugs[0]));

#include <stdbool.h>

#include "app_state.h"
#include "durations.h"
#include "journal_event.h"
#include "plug_exchange.h"
#include "provisioning.h"
#include "sim_clock.h"
#include "sim_plug.h"
#include "transition.h"
#include "view.h"

#define AT(hour, minute) ((hour) * 60 + (minute))

// Les plages de la scène, celles d'EXE-05 : la prise est allumée de 9:00 à 11:00 et de 18:00 à 19:00, tous les jours.
enum {
    TIGRE,    // 9:00–10:00.
    GLACIER,  // 9:30–11:00.
    MUSIQUE,  // 18:00–19:00.
    OBJECTIF, // 12:00–14:00, aucun jour.
};

typedef struct {
    sim_clock_t clock;
    sim_plug_t plugs[2];
    app_state_t state;
    app_saved_t flash;
    effects_t effects;
    bool off;               // Contrôleur éteint.
    // L'heure du contrôleur et le serveur.
    int64_t shift_ms;       // Ce qu'elle a d'avance.
    bool clock_known;
    bool server_answers;
    network_result_t server_failure; // Sinon, la cause.
    int server_count;
    // L'échange.
    bool pending;
    exchange_request_t request;
    exchange_report_t report;
    uint32_t abandoned;
    int exchange_count, failure_count, correction_count;
    void (*on_call)(const char *method); // Avant chaque message, s'il existe.
    bool check_safety;      // Vérifier après chaque message que la prise s'éteindra seule.
    // Le journal.
    int noted[JOURNAL_ERROR + 1];
    char error[200];        // La dernière.
    unsigned causes;        // Toutes celles notées.
} plug_scene_t;

extern plug_scene_t plug_scene;
extern const plug_port_t PLUG_SCENE_PORT;

void plug_scene_init(void);
// La même chose au départ, mais avec deux prises neuves et aucune en service.
void plug_scene_init_new(void);

int64_t plug_scene_utc(void); // L'heure du contrôleur.

// Donne l'action, puis fait les échanges qu'elle demande.
void plug_scene_do(action_t action);
void plug_scene_do_type(action_type_t type);
// Réveillent l'écran s'il le faut, puis touchent.
void plug_scene_order(button_t button); // Dans la feuille.
void plug_scene_toggle(int slot);

void plug_scene_wait(int64_t ms);
void plug_scene_go_to(int hour, int minute); // La prochaine fois qu'il est cette heure.
void plug_scene_stop(void);    // Le contrôleur s'éteint, batterie vide.
void plug_scene_restart(action_type_t cause);

void plug_scene_forget_notes(void);
view_t plug_scene_view(void);
// Un message à la prise qui ne vient pas du contrôleur.
void plug_scene_intrude(int plug, const char *method, const char *params);
