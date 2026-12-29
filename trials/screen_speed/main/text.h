// SPDX-License-Identifier: MPL-2.0
#pragma once

#include <stdbool.h>

// Petite police de 5 x 7 points : majuscules, chiffres et quelques signes.
#define TEXT_CELL_WIDTH 6
#define TEXT_CELL_HEIGHT 7

// Dit si le point (x, y), compté depuis le coin du texte, est encré.
bool text_ink(const char *text, int scale, int x, int y);
