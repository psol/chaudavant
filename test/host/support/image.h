// SPDX-License-Identifier: MPL-2.0
#pragma once

// Image en mémoire, un octet par pixel.

#include <stdbool.h>
#include <stdint.h>

#define IMAGE_BLACK 0
#define IMAGE_WHITE 255

typedef struct {
    int width, height;
    uint8_t *pixels;
} image_t;

image_t image_create(int width, int height);  // Blanche.
void image_free(image_t *image);

uint8_t image_get(const image_t *image, int x, int y);
void image_set(image_t *image, int x, int y, uint8_t shade);
bool image_equal(const image_t *a, const image_t *b);

// Lit un PNG. Une image illisible ou absente a une largeur de 0.
image_t image_read(const char *path);
