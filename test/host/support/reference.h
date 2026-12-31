// SPDX-License-Identifier: MPL-2.0
#pragma once

// Écrans de référence : l'image dessinée est comparée, pixel par pixel, à test/host/references/<nom>.png.
//
//     reference_check(&image, "ring_two_slots", REFERENCE_PLAIN);
//
// En cas d'écart, le test échoue et écrit trois images dans build-host/differences/ :
// <nom>-expected.png, <nom>-actual.png et <nom>-difference.png. GitHub les garde avec la PR.
//
// Pour créer ou remplacer les références : cmake --build build-host --target update_references
// Voir « Quand une image change » dans specs/testing.md avant de s'en servir.

#include "image.h"

typedef enum {
    REFERENCE_PLAIN,
    // L'image montre le chat ou le lettrage : le PNG porte la mention du logo, voir assets/logo/AGENTS.md.
    REFERENCE_WITH_LOGO,
} reference_kind_t;

// Un écran de référence n'a que du noir et du blanc : un gris fait échouer le test.
void reference_check(const image_t *image, const char *name, reference_kind_t kind);

// Comparaison seule, sans faire échouer le test --------------------------------------------------

typedef struct {
    bool has_reference, same_size;
    int count;                     // Pixels différents.
    int left, top, right, bottom;  // Zone qui les contient, bornes comprises.
} difference_t;

// Compare image au PNG `path`. En cas d'écart, écrit les trois images dans `folder`.
difference_t reference_compare(const image_t *image, const char *path, const char *folder, const char *name,
                               reference_kind_t kind);
bool reference_write(const image_t *image, const char *path, reference_kind_t kind);
