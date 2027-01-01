// SPDX-License-Identifier: MPL-2.0
#pragma once

// Le cadran de réglage (SAI-10) : il suit le doigt et se dessine par-dessus l'écran du jour, dans la même page. Sans
// matériel. Ses gestes et ses mesures sont dans specs/screen_design.md, son déroulé dans specs/design.md.
//
// La boucle principale garde son état et appelle ces fonctions. Le doigt va plus vite que l'écran : elles retiennent
// l'heure visée sans la dessiner, et la boucle la dessine quand l'écran est libre.
//
//     dial_open(&dial, &slot, end, minute, finger);
//     dial_press(), dial_move(), dial_lift()       // Ce que fait le doigt. Ne dessine rien.
//     minute = dial_aimed(&dial);                  // Quand l'écran est libre. L'état la reçoit, et la corrige parfois.
//     if (dial_draw(&dial, &page, minute)) ...     // L'image change : l'afficher.
//     dial_seen(&dial);                            // Cette image est affichée.

#include <stdbool.h>
#include <stdint.h>

#include "paint.h"
#include "slots.h"

#define MINUTE_NONE (-1)

// Un point du doigt. De `ms`, seuls les écarts comptent.
typedef struct {
    int x, y;
    uint32_t ms;
} finger_t;

typedef struct {
    point_t center;
    char name[SLOT_NAME_SIZE];
    bool end; // L'heure de fin, sinon celle de début.
    // Les heures, de 0 à 1439 minutes.
    int drawn; // Celle de l'image, affichée ou en cours de dessin. MINUTE_NONE avant la première.
    int kept;  // Celle que garde un lever : `drawn`, ou la dernière choisie en posant le doigt.
    int aimed; // Celle que désigne le doigt.
    bool seen; // L'utilisateur voit ce cadran.
    // Le geste en cours.
    bool moving;     // Le doigt a quitté l'endroit où il a ouvert le cadran.
    bool on_hours;   // Il est passé sur les heures : les minutes réagissent.
    bool on_minutes; // Il règle les minutes, jusqu'au lever.
    int sector;      // Le chiffre désigné, de 0 à 11, ou -1.
    finger_t start;
    finger_t rest;   // Où le doigt s'attarde, et depuis quand.
} dial_t;

// Le doigt vient de toucher, sur l'écran du jour, l'heure `minute` de cette plage. Le cadran se place sous lui.
void dial_open(dial_t *dial, const slot_t *slot, bool end, int minute, finger_t finger);

// Le doigt se pose sur le cadran : il choisit tout de suite. Puis il glisse, et se lève.
void dial_press(dial_t *dial, finger_t finger);
void dial_move(dial_t *dial, finger_t finger);
void dial_lift(dial_t *dial);

// L'heure à montrer dans la prochaine image. La première montre toujours l'heure de départ.
int dial_aimed(const dial_t *dial);
// Dessine cette heure : tout le cadran la première fois, puis les seules cases qui changent. Faux si rien ne change.
bool dial_draw(dial_t *dial, page_t *page, int minute);
// Le dernier dessin est fini.
void dial_seen(dial_t *dial);

// La zone sensible, autour de `center`. Une marge s'y ajoute, comme aux autres zones.
sector_t dial_area(void);
