// SPDX-License-Identifier: MPL-2.0
#pragma once

// Ce qui diffère entre deux pages, pour ne redessiner que cela. Fonction pure.

#include "paint.h"

#define PAGE_CHANGES_MAX 12
#define PAGE_TILE 32 // Les zones sont faites de carreaux de ce côté, en pixels.

// Rend le nombre de zones, 0 si les pages sont identiques. Elles ne se recouvrent pas et contiennent tous les pixels
// différents. Les deux pages ont la même taille.
int page_changes(const page_t *before, const page_t *after, rect_t zones[PAGE_CHANGES_MAX]);
