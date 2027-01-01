// SPDX-License-Identifier: MPL-2.0
// La file d'actions seule. Avec le doigt et l'écran, elle est dans test_main_loop.c.
#include "action_queue.h"
#include "random_runs.h"
#include "unity.h"

static action_queue_t queue;
static action_t popped[ACTION_QUEUE_SIZE];

static bool push(int value)
{
    return action_queue_push(&queue, (action_t){.type = ACTION_SLOT, .value = value});
}

static size_t pop(void)
{
    return action_queue_pop(&queue, popped, ACTION_QUEUE_SIZE);
}

void setUp(void)
{
    action_queue_init(&queue);
}

void tearDown(void)
{
}

static void test_actions_keep_their_order(void)
{
    // Plusieurs tours du tableau.
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_TRUE(push(2 * i));
        TEST_ASSERT_TRUE(push(2 * i + 1));
        TEST_ASSERT_EQUAL_INT(1, action_queue_pop(&queue, popped, 1));
        TEST_ASSERT_EQUAL_INT(2 * i, popped[0].value);
        TEST_ASSERT_TRUE(action_queue_is_ready(&queue));
        TEST_ASSERT_EQUAL_INT(1, pop());
        TEST_ASSERT_EQUAL_INT(2 * i + 1, popped[0].value);
        TEST_ASSERT_FALSE(action_queue_is_ready(&queue));
    }
    TEST_ASSERT_EQUAL_INT(0, pop());
}

static void test_full_queue_refuses_without_losing_what_it_holds(void)
{
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        TEST_ASSERT_TRUE(push(i));
    }
    TEST_ASSERT_FALSE(push(99));
    TEST_ASSERT_EQUAL_INT(ACTION_QUEUE_SIZE, pop());
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT(i, popped[i].value);
    }
}

// Des opérations au hasard, comparées à une description plus simple et sans tableau circulaire de la file.
static void random_operations(random_t *random)
{
    enum { OPERATIONS = 500 };
    int expected[OPERATIONS], first = 0, last = 0;
    action_queue_init(&queue);
    for (int i = 0; i < OPERATIONS; i++) {
        if (random_chance(random, 80)) {
            bool full = last - first == ACTION_QUEUE_SIZE;
            TEST_ASSERT_EQUAL(!full, push(i));
            if (!full) {
                expected[last++] = i;
            }
        } else {
            int max = random_between(random, 1, ACTION_QUEUE_SIZE), count = action_queue_pop(&queue, popped, max);
            TEST_ASSERT_EQUAL_INT(last - first < max ? last - first : max, count);
            for (int j = 0; j < count; j++) {
                TEST_ASSERT_EQUAL_INT(expected[first++], popped[j].value);
            }
        }
        TEST_ASSERT_EQUAL(first < last, action_queue_is_ready(&queue));
    }
}

static void test_random_operations(void)
{
    random_runs(500, random_operations);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_actions_keep_their_order);
    RUN_TEST(test_full_queue_refuses_without_losing_what_it_holds);
    RUN_TEST(test_random_operations);
    return UNITY_END();
}
