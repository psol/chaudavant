// SPDX-License-Identifier: MPL-2.0
#pragma once

// Suites au hasard : le même essai, répété avec des tirages différents. En cas d'échec, le numéro du
// tirage s'affiche.
//
//     static void one_run(random_t *random) { ... TEST_ASSERT_... }
//     static void test_something(void) { random_runs(2000, one_run); }
//
// Les tirages sont les mêmes à chaque fois : une PR n'échoue pas à cause d'un cas sans rapport.
//
//     RANDOM_SEED=1234 build-host/test_something     rejoue un seul tirage
//     RANDOM_RUNS=100000 build-host/test_something   en essaie davantage

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t state;
    uint32_t seed;
} random_t;

void random_init(random_t *random, uint32_t seed);

int random_between(random_t *random, int low, int high);  // Bornes comprises.
bool random_chance(random_t *random, int percent);

typedef void (*random_run_t)(random_t *random);
void random_runs(int count, random_run_t run);
