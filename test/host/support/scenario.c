// SPDX-License-Identifier: MPL-2.0
#include "scenario.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "unity.h"

void scenario_init(scenario_t *scenario, sim_clock_t *clock)
{
    scenario->clock = clock;
    scenario->end_us = clock->us;
    scenario->count = scenario->played = 0;
}

static scenario_event_t *add(scenario_t *scenario, scenario_kind_t kind)
{
    TEST_ASSERT_TRUE_MESSAGE(scenario->count < SCENARIO_EVENTS, "Parcours trop long");
    scenario_event_t *event = &scenario->events[scenario->count++];
    *event = (scenario_event_t){.kind = kind, .at_us = scenario->end_us};
    return event;
}

void scenario_wait(scenario_t *scenario, int64_t ms)
{
    TEST_ASSERT_TRUE_MESSAGE(ms >= 0, "Attente négative");
    scenario->end_us += ms * 1000;
}

void scenario_tap(scenario_t *scenario, int x, int y)
{
    sim_stroke_t stroke;
    sim_stroke_begin(&stroke, x, y);
    sim_stroke_hold(&stroke, SCENARIO_TAP_MS);
    scenario_stroke(scenario, &stroke);
}

void scenario_wheel(scenario_t *scenario, scenario_wheel_t wheel)
{
    add(scenario, SCENARIO_WHEEL)->wheel = wheel;
    scenario_wait(scenario, SCENARIO_TAP_MS);
    add(scenario, SCENARIO_WHEEL_LIFT)->wheel = wheel;
    scenario_wait(scenario, SCENARIO_SAMPLE_MS);
}

void scenario_stroke(scenario_t *scenario, const sim_stroke_t *stroke)
{
    TEST_ASSERT_TRUE_MESSAGE(stroke->count > 0, "Tracé vide");
    int64_t start_us = scenario->end_us;
    for (int i = 0; i < stroke->count; i++) {
        scenario->end_us = start_us + stroke->points[i].ms * INT64_C(1000);
        scenario_event_t *event = add(scenario, SCENARIO_TOUCH);
        event->x = stroke->points[i].x;
        event->y = stroke->points[i].y;
    }
    scenario_wait(scenario, SCENARIO_SAMPLE_MS);
    add(scenario, SCENARIO_LIFT);
    scenario_wait(scenario, SCENARIO_SAMPLE_MS);
}

void scenario_call(scenario_t *scenario, scenario_call_t call, void *context)
{
    scenario_event_t *event = add(scenario, SCENARIO_CALL);
    event->call = call;
    event->context = context;
}

void scenario_random_gesture(scenario_t *scenario, random_t *random, int width, int height)
{
    int x = random_between(random, 0, width - 1), y = random_between(random, 0, height - 1);
    int kind = random_between(random, 0, 9);
    if (kind < 5) {
        scenario_tap(scenario, x, y);
    } else if (kind < 7) {
        sim_stroke_t stroke;
        sim_stroke_begin(&stroke, x, y);
        for (int i = random_between(random, 1, 4); i > 0; i--) {
            sim_stroke_line(&stroke, random_between(random, 0, width - 1), random_between(random, 0, height - 1),
                        random_between(random, 40, 600));
        }
        scenario_stroke(scenario, &stroke);
    } else if (kind < 9) {
        scenario_wheel(scenario, random_between(random, SCENARIO_WHEEL_UP, SCENARIO_WHEEL_DOWN));
    } else {
        scenario_wait(scenario, random_between(random, 0, 150) * SIM_SECOND_MS);
    }
}

// Jouer ----------------------------------------------------------------------------------------------

int64_t scenario_next_us(const scenario_t *scenario)
{
    return scenario_is_over(scenario) ? INT64_MAX : scenario->events[scenario->played].at_us;
}

bool scenario_is_over(const scenario_t *scenario)
{
    return scenario->played == scenario->count;
}

bool scenario_next(scenario_t *scenario, scenario_event_t *event)
{
    while (scenario_next_us(scenario) <= scenario->clock->us) {
        *event = scenario->events[scenario->played++];
        if (event->kind != SCENARIO_CALL) {
            return true;
        }
        event->call(event->context);
    }
    return false;
}

void scenario_play(scenario_t *scenario, scenario_advance_t advance, scenario_deliver_t deliver, void *context)
{
    while (true) {
        // Une attente à la fin du parcours compte aussi.
        int64_t until_us = scenario_is_over(scenario) ? scenario->end_us : scenario_next_us(scenario);
        if (until_us > scenario->clock->us) {
            if (advance) {
                advance(until_us, context);
            } else {
                sim_clock_advance_us(scenario->clock, until_us - scenario->clock->us);
            }
        }
        if (scenario_is_over(scenario)) {
            return;
        }
        scenario_event_t event;
        TEST_ASSERT_TRUE_MESSAGE(scenario->clock->us >= until_us, "La fonction « advance » n'a pas avancé l'horloge");
        while (scenario_next(scenario, &event)) {
            deliver(&event, context);
        }
    }
}

// Tracés ---------------------------------------------------------------------------------------------

static void add_point(sim_stroke_t *stroke, int ms, int x, int y)
{
    TEST_ASSERT_TRUE_MESSAGE(stroke->count < STROKE_POINTS, "Tracé trop long");
    stroke->points[stroke->count++] = (sim_stroke_point_t){ms, x, y};
}

static sim_stroke_point_t last_point(const sim_stroke_t *stroke)
{
    TEST_ASSERT_TRUE_MESSAGE(stroke->count > 0, "Tracé sans début");
    return stroke->points[stroke->count - 1];
}

void sim_stroke_begin(sim_stroke_t *stroke, int x, int y)
{
    stroke->count = 0;
    add_point(stroke, 0, x, y);
}

void sim_stroke_line(sim_stroke_t *stroke, int x, int y, int ms)
{
    sim_stroke_point_t from = last_point(stroke);
    for (int t = SCENARIO_SAMPLE_MS; t < ms; t += SCENARIO_SAMPLE_MS) {
        add_point(stroke, from.ms + t, from.x + (x - from.x) * t / ms, from.y + (y - from.y) * t / ms);
    }
    add_point(stroke, from.ms + ms, x, y);
}

void sim_stroke_hold(sim_stroke_t *stroke, int ms)
{
    sim_stroke_point_t from = last_point(stroke);
    sim_stroke_line(stroke, from.x, from.y, ms);
}

void sim_stroke_turn(sim_stroke_t *stroke, int center_x, int center_y, int degrees, int ms)
{
    sim_stroke_point_t from = last_point(stroke);
    double dx = from.x - center_x, dy = from.y - center_y;
    TEST_ASSERT_TRUE_MESSAGE(ms > 0, "sim_stroke_turn : durée nulle");
    for (int t = 0; t < ms;) {
        t = t + SCENARIO_SAMPLE_MS < ms ? t + SCENARIO_SAMPLE_MS : ms;
        double angle = degrees * 3.14159265358979 / 180 * t / ms;
        // Sur l'écran, y descend : cette rotation suit le sens des aiguilles.
        add_point(stroke, from.ms + t, (int)lround(center_x + dx * cos(angle) - dy * sin(angle)),
                  (int)lround(center_y + dx * sin(angle) + dy * cos(angle)));
    }
}

void sim_stroke_read(sim_stroke_t *stroke, const char *path)
{
    char line[128], message[700];
    FILE *file = fopen(path, "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(file, path);
    stroke->count = 0;
    for (int number = 1; fgets(line, sizeof(line), file); number++) {
        int ms, x, y;
        char rest;
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0' || line[0] == '#') {
            continue;
        }
        bool valid = sscanf(line, "%d,%d,%d%c", &ms, &x, &y, &rest) == 3 &&
                     (stroke->count ? ms > last_point(stroke).ms : ms == 0);
        if (!valid || stroke->count == STROKE_POINTS) {
            fclose(file);
            snprintf(message, sizeof(message), "%.500s, ligne %d : attendu « ms,x,y », avec un temps qui part de 0 et avance",
                     path, number);
            TEST_FAIL_MESSAGE(message);
        }
        add_point(stroke, ms, x, y);
    }
    fclose(file);
    TEST_ASSERT_TRUE_MESSAGE(stroke->count > 0, path);
}
