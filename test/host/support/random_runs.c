// SPDX-License-Identifier: MPL-2.0
#include "random_runs.h"

#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "unity.h"

// Splitmix64, de Sebastiano Vigna, dans le domaine public.
static uint64_t next(random_t *random)
{
    uint64_t z = random->state += UINT64_C(0x9e3779b97f4a7c15);
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

void random_init(random_t *random, uint32_t seed)
{
    *random = (random_t){.state = seed, .seed = seed};
}

int random_between(random_t *random, int low, int high)
{
    TEST_ASSERT_TRUE_MESSAGE(low <= high, "random_between : bornes inversées");
    return low + (int)(next(random) % ((uint64_t)((int64_t)high - low) + 1));
}

bool random_chance(random_t *random, int percent)
{
    return random_between(random, 0, 99) < percent;
}

// Rend vrai si le tirage réussit. Unity quitte un test par longjmp : on prend sa place le temps du
// tirage, pour dire lequel a échoué.
static bool run_one(random_run_t run, uint32_t seed)
{
    jmp_buf outer;
    memcpy(&outer, &Unity.AbortFrame, sizeof(outer));
    volatile bool passed = false;
    if (TEST_PROTECT()) {
        random_t random;
        random_init(&random, seed);
        run(&random);
        passed = true;
    }
    memcpy(&Unity.AbortFrame, &outer, sizeof(outer));
    return passed;
}

static const char *setting(const char *name)
{
    const char *value = getenv(name);
    return value && *value ? value : NULL;
}

void random_runs(int count, random_run_t run)
{
    const char *seed = setting("RANDOM_SEED"), *runs = setting("RANDOM_RUNS");
    uint32_t first = seed ? strtoul(seed, NULL, 10) : 1;
    count = seed ? 1 : runs ? atoi(runs) : count;
    TEST_ASSERT_TRUE_MESSAGE(count > 0, "Aucun tirage demandé");
    for (int i = 0; i < count; i++) {
        if (!run_one(run, first + i)) {
            printf("\nTirage %u en échec. Pour le rejouer : RANDOM_SEED=%u, devant la commande du test\n",
                   first + i, first + i);
            TEST_ABORT();
        }
    }
}
