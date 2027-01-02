// SPDX-License-Identifier: MPL-2.0
#pragma once

// Les mesures de l'écran, en pixels. Leurs raisons sont dans specs/screen_design.md.

#define MARGIN 24
#define TITLE_Y 24     // Haut du jour affiché et de la batterie.
#define TOUCH_MARGIN 8 // On peut toucher un peu à côté d'une zone.

// L'anneau.
#define RING_X 270
#define RING_Y 440
#define RING_Y_SHEET 298    // Feuille ouverte, il remonte.
#define RING_RADIUS 198     // Milieu du trait.
#define RING_THICKNESS 5
#define RING_GAP 6          // Du milieu du trait aux plages.
#define MORNING_DEPTH 40    // Épaisseur d'une plage du matin. Celle de l'après-midi s'en déduit.
#define RING_EDGE 236       // Bord extérieur des plages de l'après-midi.
#define LANE_GAP 4          // Blanc entre deux plages qui se chevauchent.
#define OUTLINE 3           // Bord d'une plage non choisie,
#define THIN_OUTLINE 2      // et d'une plage non choisie de moins de THIN_DEPTH d'épaisseur.
#define THIN_DEPTH 10
#define NOON_HALF_WIDTH 5   // Passage de midi : minutes de chaque côté.
#define MIDNIGHT_GAP 10     // Blanc en minutes du côté de minuit, si une autre plage arrive à midi du même côté du trait.
#define NUMBER_GAP 18       // D'un chiffre au trait, ou aux plages présentes à cette heure.
#define NUMBER_NEAR 25      // Une plage à moins de ces minutes écarte le chiffre.
#define TICK_LENGTH 10
#define TICK_WIDTH 3

// Les plages autour de l'anneau. Les autres mesures dépendent de leur nombre, voir slots_around.c.
#define SLOT_LINE 5         // Épaisseur du trait d'une plage choisie.
#define NAME_WIDTH_MAX 145  // Nom le plus large accepté, en gras, à la taille de cinq plages.
#define ARC_TIME_HEIGHT 22  // Taille de la police des heures.
#define TIME_GAP 11         // Du milieu du tiret à chaque heure.
#define DASH_HALF 4.5f
#define TIME_DEPTH 48       // Hauteur de la zone à toucher des heures, depuis celle du nom.
#define DOTS_GAP 17         // Du milieu des heures à leur souligné de points.
#define DOTS_STEP 7
#define DOT_SIZE 3

// La prise au centre de l'anneau. Tout part du milieu de la prise, sauf le texte. Dessin de référence : specs/images/plug-ok.svg.
#define PLUG_RISE 32        // Du centre de l'anneau, vers le haut, au milieu de la prise.
#define PLUG_LEFT 61        // Du centre de l'anneau au bord gauche : la prise et son signe sont centrés ensemble.
#define PLUG_TOP 53
#define PLUG_SIZE 107
#define PLUG_CORNER 21
#define PLUG_STROKE 7       // Comme le trait du chat.
#define PLUG_FACE_X 8       // Du milieu du rond à gauche du centre de l'anneau.
#define PLUG_FACE_RADIUS 35
#define PLUG_HOLE_X 12      // D'un trou au milieu du rond.
#define PLUG_HOLE_Y 2
#define PLUG_HOLE_RADIUS 6
#define SIGN_X 42           // Le signe, sur le coin de la prise,
#define SIGN_Y 44
#define SIGN_RADIUS 23
#define SIGN_GAP 6          // et le blanc qui l'en sépare.
#define SIGN_DOT_STEP 11
#define SIGN_DOT_RADIUS 4
#define SIGN_ARROW_RADIUS 13 // Au milieu du trait des flèches.
#define SIGN_ARROW_STROKE 3.5f
#define SIGN_ARROW_HEAD 13   // Largeur de la pointe à sa base.
#define CENTER_TEXT_GAP 52  // Du centre de l'anneau au haut des majuscules.

// Le bandeau de message.
#define BAND_HEIGHT 96
#define BAND_LINE 6         // Trait du haut.
#define BAND_MARGIN 20      // Plus petite que MARGIN : « Prise inaccessible depuis 20:30 » touche presque son bouton.
#define BAND_ICON_RADIUS 20
#define BAND_ICON_GAP 14    // De l'icône au texte.

// Un bouton du bandeau ou de la feuille.
#define BUTTON_HEIGHT 54
#define BUTTON_NARROW 122   // « Annuler » et « Rétablir », trait compris : leurs textes sont les plus longs.
#define BUTTON_WIDE 148     // Les autres. Plus large, « Réessayer » toucherait « Prise inaccessible depuis 20:30 ».
#define BUTTON_STROKE 4
#define BUTTON_CORNER 10
#define BUTTON_TOUCH 8      // La zone à toucher commence avant le cadre, et va jusqu'au bord de l'écran.

// Le semainier.
#define WEEK_X 54           // Centre du premier petit anneau.
#define WEEK_Y 864
#define WEEK_Y_SHEET 592    // Feuille ouverte.
#define WEEK_STEP 72
#define WEEK_RADIUS 20      // Bord extérieur du trait.
#define WEEK_NAME_GAP 42    // Du centre au haut du nom du jour.
#define WEEK_TOP 30         // De la zone à toucher au centre.

// La feuille.
#define SHEET_Y 544         // Haut du trait, de l'épaisseur de celui du bandeau.
#define SHEET_ROW_Y 702     // Milieu de la première ligne.
#define SHEET_ROW_STEP 70
