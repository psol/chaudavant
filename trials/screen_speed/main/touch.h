// SPDX-License-Identifier: MPL-2.0
#pragma once

// Lecture du contrôleur tactile GT911, dans sa propre tâche.

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool down;      // false : le doigt vient de se lever, x et y ne valent rien.
    int x, y;       // Coordonnées de l'écran.
    int64_t at_us;  // Heure de la lecture.
} touch_sample_t;

// Correction des coordonnées, mesurée en touchant des repères affichés.
typedef struct {
    float x_scale, x_offset, y_scale, y_offset;
} touch_calibration_t;

bool touch_init(void);

// NULL : coordonnées brutes. La calibration enregistrée survit au redémarrage.
void touch_calibrate(const touch_calibration_t *calibration);
bool touch_load_calibration(void);
bool touch_save_calibration(void);

// Prend le point suivant de la file. false si rien n'arrive dans le délai.
bool touch_next(touch_sample_t *sample, int timeout_ms);
void touch_flush(void);

// Température lue par le SHT30 : la durée d'un dessin peut en dépendre.
bool touch_read_temperature(float *celsius);
