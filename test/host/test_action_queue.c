// SPDX-License-Identifier: MPL-2.0
// La file d'actions, d'abord seule, puis entre des gestes et un écran simulé plus lent qu'eux.
#include "action_queue.h"
#include "random_runs.h"
#include "scenario.h"
#include "sim_clock.h"
#include "sim_screen.h"
#include "unity.h"

static action_queue_t queue;
static action_t popped[ACTION_QUEUE_SIZE];

static bool push(action_role_t role, action_type_t type, int value)
{
    return action_queue_push(&queue, (action_t){.role = role, .type = type, .value = value});
}

static size_t pop(void)
{
    return action_queue_pop(&queue, popped, ACTION_QUEUE_SIZE);
}

// Un petit produit autour de la file ------------------------------------------------------------------
//
// À gauche de l'écran, chaque appui compte. À droite, le doigt règle une valeur, égale à x. L'image écrit les
// deux nombres en binaire : on relit ainsi ce que voit l'utilisateur.

#define WIDTH 540
#define HEIGHT 32
#define SLIDER_X 100
#define BITS 16

typedef struct {
    int value, taps;
} state_t;

static sim_clock_t sim_time;
static sim_screen_t screen;
static scenario_t scenario;
static state_t state, drawn; // drawn : l'état de la dernière image lancée.
static bool drawing;
static int draws, step_max;  // step_max : le plus grand écart entre deux images.
static bool finger_down, on_slider;
static int finger_x;
static int touch_value;      // Valeur choisie en posant le doigt.
static bool lifted;          // Depuis le lever, la valeur ne doit plus changer.
static int lifted_value;

static uint8_t shade(int x, int y, const void *context)
{
    const state_t *image = context;
    int number = y == 0 ? image->value : image->taps;
    return x < BITS && (number >> x & 1) ? IMAGE_BLACK : IMAGE_WHITE;
}

static state_t seen(void)
{
    state_t result = {0};
    sim_screen_update(&screen);
    for (int x = 0; x < BITS; x++) {
        result.value |= (image_get(&screen.shown, x, 0) == IMAGE_BLACK) << x;
        result.taps |= (image_get(&screen.shown, x, 1) == IMAGE_BLACK) << x;
    }
    return result;
}

static void apply(const action_t *action)
{
    if (action->type == ACTION_SLOT) {
        state.taps++;
    } else if (action->type == ACTION_DIAL) {
        state.value = action->value;
    } else if (action->type == ACTION_WHEEL_UP) {
        state.value += action->value;
    } else if (action->type == ACTION_LIFT) {
        // La valeur retenue est affichée ou en cours de dessin. Seul l'appui qui commence le geste peut attendre.
        TEST_ASSERT_TRUE(state.value == drawn.value || state.value == touch_value);
        lifted = true;
        lifted_value = state.value;
    }
}

// Un tour de la boucle principale, comme dans action_queue.h.
static void turn(void)
{
    if (drawing && sim_screen_is_idle(&screen)) {
        drawing = false;
        push(ACTION_DRAWN, ACTION_SCREEN_DRAWN, 0);
    }
    size_t count = pop();
    for (size_t i = 0; i < count; i++) {
        apply(&popped[i]);
    }
    TEST_ASSERT_TRUE_MESSAGE(!lifted || state.value == lifted_value, "La valeur a changé après le lever");
    if (!drawing && (state.value != drawn.value || state.taps != drawn.taps)) {
        int step = state.value > drawn.value ? state.value - drawn.value : drawn.value - state.value;
        step_max = step > step_max ? step : step_max;
        drawn = state;
        drawing = true;
        draws++;
        action_queue_drawing_started(&queue);
        sim_area_t area = {0, 0, WIDTH, HEIGHT};
        sim_screen_load(&screen, area, shade, &drawn);
        sim_screen_start(&screen, area);
    }
}

// Entre deux gestes, la boucle ne se réveille qu'à la fin d'un dessin.
static void advance(int64_t until_us, void *context)
{
    (void)context;
    turn();
    while (sim_clock_us(&sim_time) < until_us) {
        TEST_ASSERT_FALSE_MESSAGE(action_queue_is_ready(&queue), "La boucle dort alors qu'une action attend");
        int64_t next = until_us;
        for (int i = 0; i < SIM_SCREEN_DRAWINGS; i++) {
            if (screen.drawings[i].busy && screen.drawings[i].end_us < next) {
                next = screen.drawings[i].end_us;
            }
        }
        TEST_ASSERT_TRUE_MESSAGE(next > sim_clock_us(&sim_time), "La boucle tourne sans rien faire");
        sim_clock_advance_us(&sim_time, next - sim_clock_us(&sim_time));
        turn();
    }
}

// La saisie : un appui agit dès que le doigt se pose, puis le glissé donne des répétitions.
static void deliver(const scenario_event_t *event, void *context)
{
    (void)context;
    if (event->kind == SCENARIO_LIFT) {
        push(ACTION_RELEASED, ACTION_LIFT, 0);
        finger_down = false;
    } else if (event->kind == SCENARIO_TOUCH && !finger_down) {
        finger_down = true;
        on_slider = event->x >= SLIDER_X;
        finger_x = event->x;
        if (on_slider) {
            lifted = false;
            touch_value = event->x;
            push(ACTION_SINGLE, ACTION_DIAL, event->x);
        } else {
            push(ACTION_SINGLE, ACTION_SLOT, 0);
        }
    } else if (event->kind == SCENARIO_TOUCH && on_slider && event->x != finger_x) {
        finger_x = event->x;
        push(ACTION_REPEATED, ACTION_DIAL, event->x);
    }
    turn();
}

static void start_product(int draw_ms)
{
    action_queue_init(&queue);
    sim_clock_init(&sim_time, 0);
    sim_screen_free(&screen);
    sim_screen_init(&screen, &sim_time, WIDTH, HEIGHT);
    screen.draw_ms = draw_ms;
    scenario_init(&scenario, &sim_time);
    state = drawn = (state_t){0};
    drawing = finger_down = on_slider = lifted = false;
    draws = step_max = touch_value = 0;
}

static void play(void)
{
    scenario_play(&scenario, advance, deliver, NULL);
}

void setUp(void)
{
    start_product(SIM_SCREEN_A2_MS);
}

void tearDown(void)
{
    sim_screen_free(&screen);
    screen = (sim_screen_t){0};
}

// La file seule ------------------------------------------------------------------------------------------

static void test_actions_keep_their_order(void)
{
    // Plusieurs tours du tableau.
    for (int i = 0; i < 100; i++) {
        TEST_ASSERT_TRUE(push(ACTION_SINGLE, ACTION_SLOT, 2 * i));
        TEST_ASSERT_TRUE(push(ACTION_SINGLE, ACTION_SLOT, 2 * i + 1));
        TEST_ASSERT_EQUAL_INT(1, action_queue_pop(&queue, popped, 1));
        TEST_ASSERT_EQUAL_INT(2 * i, popped[0].value);
        TEST_ASSERT_EQUAL_INT(1, pop());
        TEST_ASSERT_EQUAL_INT(2 * i + 1, popped[0].value);
    }
    TEST_ASSERT_EQUAL_INT(0, pop());
}

static void test_full_queue_refuses_without_losing_what_it_holds(void)
{
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        TEST_ASSERT_TRUE(push(ACTION_SINGLE, ACTION_SLOT, i));
    }
    TEST_ASSERT_FALSE(push(ACTION_SINGLE, ACTION_SLOT, 99));
    TEST_ASSERT_EQUAL_INT(ACTION_QUEUE_SIZE, pop());
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        TEST_ASSERT_EQUAL_INT(i, popped[i].value);
    }
}

// Une file pleine ne bloque pas le geste en cours, et n'oublie pas qu'il est fini.
static void test_full_queue_still_sees_drawn_and_released(void)
{
    action_queue_drawing_started(&queue);
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        push(ACTION_SINGLE, ACTION_SLOT, i);
    }
    TEST_ASSERT_TRUE(push(ACTION_REPEATED, ACTION_DIAL, 5));
    TEST_ASSERT_FALSE(push(ACTION_DRAWN, ACTION_SCREEN_DRAWN, 0));
    pop();
    TEST_ASSERT_TRUE(action_queue_is_ready(&queue));
    for (int i = 0; i < ACTION_QUEUE_SIZE; i++) {
        push(ACTION_SINGLE, ACTION_SLOT, i);
    }
    TEST_ASSERT_FALSE(push(ACTION_RELEASED, ACTION_LIFT, 0));
    pop();
    TEST_ASSERT_FALSE(action_queue_is_ready(&queue));
}

static void test_only_the_last_repetition_waits(void)
{
    for (int i = 0; i < 1000; i++) {
        TEST_ASSERT_TRUE(push(ACTION_REPEATED, ACTION_DIAL, i));
    }
    TEST_ASSERT_EQUAL_INT(1, pop());
    TEST_ASSERT_EQUAL_INT(999, popped[0].value);
    TEST_ASSERT_EQUAL_INT(0, pop());
}

static void test_repetition_waits_for_the_end_of_the_drawing(void)
{
    action_queue_drawing_started(&queue);
    push(ACTION_REPEATED, ACTION_DIAL, 5);
    TEST_ASSERT_FALSE(action_queue_is_ready(&queue));
    TEST_ASSERT_EQUAL_INT(0, pop());
    push(ACTION_DRAWN, ACTION_SCREEN_DRAWN, 0);
    TEST_ASSERT_TRUE(action_queue_is_ready(&queue));
    // L'état reçoit aussi « dessin terminé », avant la répétition.
    TEST_ASSERT_EQUAL_INT(2, pop());
    TEST_ASSERT_EQUAL_INT(ACTION_DRAWN, popped[0].role);
    TEST_ASSERT_EQUAL_INT(5, popped[1].value);
    TEST_ASSERT_FALSE(action_queue_is_ready(&queue));
}

// Une répétition en attente ne retarde ni l'horloge, ni la prise, ni un appui.
static void test_waiting_repetition_does_not_delay_the_others(void)
{
    action_queue_drawing_started(&queue);
    push(ACTION_REPEATED, ACTION_DIAL, 5);
    push(ACTION_SINGLE, ACTION_SLOT, 1);
    TEST_ASSERT_EQUAL_INT(1, pop());
    TEST_ASSERT_EQUAL_INT(ACTION_SLOT, popped[0].type);
}

// Une répétition qui ne change pas l'image ne lance pas de dessin : la suivante ne doit pas l'attendre.
static void test_repetition_without_drawing_does_not_block(void)
{
    push(ACTION_REPEATED, ACTION_DIAL, 5);
    TEST_ASSERT_EQUAL_INT(1, pop());
    push(ACTION_REPEATED, ACTION_DIAL, 6);
    TEST_ASSERT_EQUAL_INT(1, pop());
}

// Si l'appelant demande peu d'actions, la répétition reste la dernière.
static void test_repetition_comes_last_even_with_a_small_buffer(void)
{
    push(ACTION_REPEATED, ACTION_DIAL, 5);
    push(ACTION_SINGLE, ACTION_SLOT, 1);
    push(ACTION_SINGLE, ACTION_SLOT, 2);
    for (int i = 1; i <= 3; i++) {
        TEST_ASSERT_EQUAL_INT(1, action_queue_pop(&queue, popped, 1));
        TEST_ASSERT_EQUAL_INT(i == 3 ? 5 : i, popped[0].value);
    }
    TEST_ASSERT_EQUAL_INT(0, action_queue_pop(&queue, popped, 1));
}

static void test_release_only_drops_the_gesture_that_ends(void)
{
    push(ACTION_REPEATED, ACTION_DIAL, 5);
    push(ACTION_SINGLE, ACTION_SLOT, 1);
    push(ACTION_RELEASED, ACTION_LIFT, 0);
    push(ACTION_REPEATED, ACTION_DIAL, 6); // Le geste suivant.
    TEST_ASSERT_EQUAL_INT(3, pop());
    TEST_ASSERT_EQUAL_INT(ACTION_SLOT, popped[0].type);
    TEST_ASSERT_EQUAL_INT(ACTION_LIFT, popped[1].type);
    TEST_ASSERT_EQUAL_INT(6, popped[2].value);
}

// Des opérations au hasard, comparées à une description plus simple et sans tableau circulaire de la file.
static void random_operations(random_t *random)
{
    enum { OPERATIONS = 500 };
    int expected[OPERATIONS], first = 0, last = 0, repeated = -1;
    bool is_drawing = false;
    action_queue_init(&queue);
    for (int i = 0; i < OPERATIONS; i++) {
        int operation = random_between(random, 0, 9);
        if (operation < 6) {
            action_role_t role = operation < 3 ? ACTION_SINGLE : operation == 3 ? ACTION_REPEATED
                                 : operation == 4 ? ACTION_RELEASED : ACTION_DRAWN;
            bool full = last - first == ACTION_QUEUE_SIZE;
            TEST_ASSERT_EQUAL(role == ACTION_REPEATED || !full, push(role, 0, i));
            if (role == ACTION_REPEATED) {
                repeated = i;
            } else if (!full) {
                expected[last++] = i;
            }
            if (role == ACTION_RELEASED) {
                repeated = -1;
            } else if (role == ACTION_DRAWN) {
                is_drawing = false;
            }
        } else if (operation == 6) {
            action_queue_drawing_started(&queue);
            is_drawing = true;
        } else if (operation == 7) {
            size_t max = random_between(random, 1, ACTION_QUEUE_SIZE), count = action_queue_pop(&queue, popped, max);
            for (size_t j = 0; j < count; j++) {
                if (first < last) {
                    TEST_ASSERT_EQUAL_INT(expected[first++], popped[j].value);
                } else {
                    TEST_ASSERT_FALSE(is_drawing);
                    TEST_ASSERT_EQUAL_INT(repeated, popped[j].value);
                    repeated = -1;
                }
            }
            if (count < max) {
                TEST_ASSERT_EQUAL_INT(last, first);
                TEST_ASSERT_TRUE(repeated < 0 || is_drawing);
            }
        }
        TEST_ASSERT_EQUAL(first < last || (repeated >= 0 && !is_drawing), action_queue_is_ready(&queue));
    }
}

static void test_random_operations(void)
{
    random_runs(500, random_operations);
}

// Avec l'écran simulé --------------------------------------------------------------------------------------

static const int DRAW_MS[] = {1, SIM_SCREEN_A2_MS, SIM_SCREEN_GC16_MS, 3000};
#define DRAW_COUNT ((int)(sizeof(DRAW_MS) / sizeof(DRAW_MS[0])))

// Le doigt glisse vite et se lève à différents moments du dessin.
static void test_SAI_02_1_slide_keeps_the_last_value_shown(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        for (int slide_ms = 100; slide_ms <= 1500; slide_ms += 50) {
            start_product(DRAW_MS[i]);
            sim_stroke_t stroke;
            sim_stroke_begin(&stroke, 150, 10);
            sim_stroke_line(&stroke, 150 + slide_ms / 5, 10, slide_ms);
            scenario_stroke(&scenario, &stroke);
            play();
            TEST_ASSERT_TRUE(lifted);
            // Le dessin en cours au lever est le dernier : il montre la valeur retenue.
            int draws_at_lift = draws;
            advance(sim_clock_us(&sim_time) + INT64_C(20000000), NULL);
            TEST_ASSERT_EQUAL_INT(draws_at_lift, draws);
            TEST_ASSERT_EQUAL_INT(lifted_value, seen().value);
            TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
        }
    }
}

// Si le doigt s'arrête avant de se lever, on obtient bien la valeur visée.
static void test_slide_reaches_the_value_when_the_finger_waits(void)
{
    sim_stroke_t stroke;
    sim_stroke_begin(&stroke, 150, 10);
    sim_stroke_line(&stroke, 400, 10, 500);
    sim_stroke_hold(&stroke, 1000);
    scenario_stroke(&scenario, &stroke);
    play();
    TEST_ASSERT_EQUAL_INT(400, seen().value);
    TEST_ASSERT_GREATER_THAN_INT(2, draws);
}

// Molette tenue : un pas toutes les 20 ms. Chaque valeur est dessinée, sans saut, au rythme de l'écran.
static void test_SAI_02_1_held_wheel_draws_every_value(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        start_product(DRAW_MS[i]);
        for (int ms = 0; ms < 10000; ms += 20) {
            push(ACTION_REPEATED, ACTION_WHEEL_UP, 1);
            advance(sim_clock_us(&sim_time) + 20000, NULL);
        }
        push(ACTION_RELEASED, ACTION_LIFT, 0);
        advance(sim_clock_us(&sim_time) + INT64_C(20000000), NULL);
        TEST_ASSERT_EQUAL_INT(1, step_max);
        TEST_ASSERT_EQUAL_INT(draws, state.value);
        TEST_ASSERT_EQUAL_INT(lifted_value, seen().value);
        TEST_ASSERT_INT_WITHIN(1, 10000 / (DRAW_MS[i] < 20 ? 20 : DRAW_MS[i]), draws);
    }
}

static void test_SAI_02_2_tap_has_one_visible_effect(void)
{
    scenario_tap(&scenario, 10, 10);
    scenario_wait(&scenario, 1000);
    play();
    TEST_ASSERT_EQUAL_INT(1, seen().taps);
    TEST_ASSERT_EQUAL_INT(1, draws);
    scenario_tap(&scenario, 300, 10);
    scenario_wait(&scenario, 1000);
    play();
    TEST_ASSERT_EQUAL_INT(300, seen().value);
    TEST_ASSERT_EQUAL_INT(1, seen().taps);
    TEST_ASSERT_EQUAL_INT(2, draws);
}

static void test_SAI_02_3_taps_count_while_the_screen_draws(void)
{
    for (int i = 0; i < DRAW_COUNT; i++) {
        start_product(DRAW_MS[i]);
        for (int tap = 0; tap < 20; tap++) {
            scenario_tap(&scenario, 10, 10);
        }
        scenario_wait(&scenario, 10000);
        play();
        TEST_ASSERT_EQUAL_INT(20, seen().taps);
        TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
    }
}

// Appuis et glissés mêlés, sur un écran plus ou moins lent. apply() et turn() vérifient chaque lever.
static void random_gestures(random_t *random)
{
    start_product(random_between(random, 1, 1000));
    int taps = 0;
    for (int i = 0; i < 20; i++) {
        if (random_chance(random, 50)) {
            scenario_tap(&scenario, random_between(random, 0, SLIDER_X - 1), 10);
            taps++;
        } else {
            sim_stroke_t stroke;
            sim_stroke_begin(&stroke, random_between(random, SLIDER_X, WIDTH - 1), 10);
            for (int lines = random_between(random, 0, 3); lines > 0; lines--) {
                sim_stroke_line(&stroke, random_between(random, 0, WIDTH - 1), 10, random_between(random, 30, 800));
            }
            sim_stroke_hold(&stroke, random_between(random, 0, 500));
            scenario_stroke(&scenario, &stroke);
        }
        scenario_wait(&scenario, random_between(random, 0, 300));
    }
    scenario_wait(&scenario, 5000);
    play();
    TEST_ASSERT_EQUAL_INT(taps, seen().taps);
    TEST_ASSERT_EQUAL_INT(state.value, seen().value);
    TEST_ASSERT_EQUAL_INT(0, screen.overlap_count);
}

static void test_SAI_02_random_gestures(void)
{
    random_runs(200, random_gestures);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_actions_keep_their_order);
    RUN_TEST(test_full_queue_refuses_without_losing_what_it_holds);
    RUN_TEST(test_full_queue_still_sees_drawn_and_released);
    RUN_TEST(test_only_the_last_repetition_waits);
    RUN_TEST(test_repetition_waits_for_the_end_of_the_drawing);
    RUN_TEST(test_waiting_repetition_does_not_delay_the_others);
    RUN_TEST(test_repetition_without_drawing_does_not_block);
    RUN_TEST(test_repetition_comes_last_even_with_a_small_buffer);
    RUN_TEST(test_release_only_drops_the_gesture_that_ends);
    RUN_TEST(test_random_operations);
    RUN_TEST(test_SAI_02_1_slide_keeps_the_last_value_shown);
    RUN_TEST(test_slide_reaches_the_value_when_the_finger_waits);
    RUN_TEST(test_SAI_02_1_held_wheel_draws_every_value);
    RUN_TEST(test_SAI_02_2_tap_has_one_visible_effect);
    RUN_TEST(test_SAI_02_3_taps_count_while_the_screen_draws);
    RUN_TEST(test_SAI_02_random_gestures);
    return UNITY_END();
}
