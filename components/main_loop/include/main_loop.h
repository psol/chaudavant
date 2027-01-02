// SPDX-License-Identifier: MPL-2.0
#pragma once

// La boucle principale, seule à lire et à changer l'état d'application. Elle donne les actions à la fonction de
// transition, exécute les effets et dessine l'écran. Voir specs/design.md, « Tâches et synchronisation ».
//
//     main_loop_init(&functions);
//     ... démarrer les autres tâches : toucher, molette, prise. Elles appellent post_action() ...
//     main_loop_run(&start); // Ne revient pas.

#include <stdbool.h>
#include <stdint.h>

#include "app_state.h"
#include "journal_event.h"
#include "network.h"
#include "paint.h"

// Ce qui change dans l'image à montrer.
typedef enum {
    SHOW_SCREEN, // N'importe quoi.
    SHOW_MINUTE, // Seulement l'heure affichée.
    SHOW_DIAL,   // Un cadran s'ouvre ou suit le doigt : l'image doit venir vite. Le prochain SHOW_SCREEN efface ses traces.
} show_t;

// Ce que le firmware sait faire. Ces fonctions sont appelées par la tâche de la boucle principale.
typedef struct {
    instant_t (*now)(void);
    bool (*save)(const app_saved_t *saved); // Enregistre en flash. Rend faux en cas d'échec.
    // Lance le dessin de la page, sans attendre la fin. La page ne sert plus au retour. À la fin, même en cas d'erreur, une
    // autre tâche dépose ACTION_SCREEN_DRAWN.
    void (*show)(const page_t *page, show_t what);
    // L'échange avec la prise, voir exchange_request_t. La demande est à copier.
    void (*start_exchange)(const exchange_request_t *request);
    void (*correct)(uint32_t number);          // L'échange de ce numéro peut corriger la prise.
    void (*abandon_exchange)(uint32_t number);
    // Écrit au journal, jamais pendant un dessin. La boucle donne la charge de la batterie, pas la température.
    void (*write_journal)(const journal_event_t *event);
    // Plus rien ne retient le contrôleur éveillé, l'écran est dessiné et le journal écrit. Peut revenir, par exemple pour un
    // essai en USB.
    void (*sleep)(int seconds);
} main_loop_functions_t;

typedef struct {
    app_saved_t saved; // Relu en flash, ou des zéros.
    bool saved_is_unreadable; // Il y avait quelque chose en flash, mais d'illisible. À noter au journal, et à montrer.
    bool clock_known;  // Lu sur l'horloge RTC.
    int charge;        // Lu sur la batterie.
    action_type_t cause; // ACTION_WOKEN_BY_WHEEL ou ACTION_WOKEN_BY_CLOCK.
} main_loop_start_t;

void main_loop_init(const main_loop_functions_t *functions);
_Noreturn void main_loop_run(const main_loop_start_t *start);

// Pour les autres tâches ------------------------------------------------------------------------------

// Dépose une action et réveille la boucle. Si la file est pleine, attend et recommence. C'est le seul chemin vers l'état.
// La boucle principale ne l'appelle jamais : elle s'attendrait elle-même.
void post_action(action_t action);

// Le doigt est encore posé : un point, et l'heure de sa mesure. Si la file est pleine, ce point est perdu : le suivant
// arrive 21 ms plus tard, alors qu'un appui ou un lever doit attendre sa place.
void post_finger_move(int x, int y, uint32_t ms);

// L'échange est fini : copie le rapport dans sa boîte aux lettres, puis dépose ACTION_EXCHANGE_DONE.
void post_exchange_report(const exchange_report_t *report);

// Pour la saisie, à la console ou plus tard dans le navigateur. Une seule tâche à la fois. ------------------

// Commence un mode technique et attend qu'aucun échange ne soit en cours. Aucun autre ne commence ensuite,
// jusqu'à end_technical_mode(). Faux si le mode est refusé : sans prise pour activer son WiFi, ou si un autre
// mode est en cours. Un mode finit seul après MODE_DELAY_MS. L'appeler de nouveau dans le même mode repousse cette fin, sauf pour MODE_PLUG_WIFI.
bool start_technical_mode(technical_mode_t mode);
// La fin du mode lance un échange.
void end_technical_mode(void);

// Pendant un mode technique. Demandent un changement de plage (`type` : ACTION_SLOT_ADDED, ACTION_SLOT_RENAMED ou
// ACTION_SLOT_REMOVED) et attendent la réponse, puis lisent le programme. Le changement part à la prise à la fin du mode.
slot_result_t change_slots(action_type_t type, const slot_request_t *request);
program_t read_program(void);

// La prise en service, même sans mode technique. Faux s'il n'y en a pas, ou si la boucle n'a pas encore démarré.
bool read_plug(plug_address_t *address);

// Pendant un mode technique. Lit le serveur de temps, le dit à l'état et note au journal une heure corrigée.
server_reading_t read_time_server(void);

// Pour toutes les tâches -------------------------------------------------------------------------------

// Un événement à noter au journal, copié avec ce qu'il désigne. Il n'y a ni température ni charge à donner. Pour un échange,
// à appeler avant post_exchange_report() : sinon, la boucle pourrait s'endormir sans l'écrire. Si la file est pleine, attend.
void post_journal_event(const journal_event_t *event);
