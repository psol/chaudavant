// SPDX-License-Identifier: MPL-2.0
// Le doigt sur le cadran.
#include "dial.h"

#include <math.h>
#include <string.h>

#include "dial_layout.h"
#include "layout.h"

#define DEGREE ((float)M_PI / 180)
#define SECTOR_DEGREES 30 // Un chiffre sur douze.
#define HALF_DAY_HOURS 12

static int clamp(int value, int min, int max)
{
    return value < min ? min : value > max ? max : value;
}

static bool is_within(finger_t a, finger_t b, float distance)
{
    return hypotf(a.x - b.x, a.y - b.y) <= distance;
}

void dial_open(dial_t *dial, const slot_t *slot, bool end, int minute, finger_t finger)
{
    bool below = finger.y > RING_Y;
    *dial = (dial_t){
        .center = {clamp(finger.x, DIAL_X_MIN, DIAL_X_MAX),
                   below ? clamp(finger.y, DIAL_BOTTOM_MIN, DIAL_BOTTOM_MAX)
                         : clamp(finger.y, DIAL_TOP_MIN, DIAL_TOP_MAX)},
        .end = end,
        .drawn = MINUTE_NONE,
        .kept = minute,
        .aimed = minute,
        .sector = -1,
        .start = finger,
        .rest = finger,
    };
    memcpy(dial->name, slot->name, sizeof(dial->name));
}

// Où est le doigt. L'angle part du haut, en degrés.
static float find_radius(const dial_t *dial, finger_t finger)
{
    return hypotf(finger.x - dial->center.x, finger.y - dial->center.y);
}

// Désigne le chiffre sous le doigt. Près de la limite de deux chiffres, garde celui d'avant.
static void find_sector(dial_t *dial, finger_t finger)
{
    float angle = atan2f(finger.x - dial->center.x, dial->center.y - finger.y) / DEGREE;
    float away = fabsf(remainderf(angle - dial->sector * SECTOR_DEGREES, 360));
    if (dial->sector < 0 || away > SECTOR_DEGREES / 2.0f + DIAL_STEADY_DEGREES) {
        dial->sector = ((int)lroundf(angle / SECTOR_DEGREES) + 12) % 12;
    }
}

static void choose_hour(dial_t *dial, finger_t finger)
{
    float limit = DIAL_LINE;
    if (dial->sector >= 0) { // Une heure est déjà choisie par ce geste.
        limit += dial->aimed / 60 < HALF_DAY_HOURS ? DIAL_STEADY : -DIAL_STEADY;
    }
    find_sector(dial, finger);
    int hour = dial->sector + (find_radius(dial, finger) >= limit ? HALF_DAY_HOURS : 0);
    dial->aimed = hour * 60 + dial->aimed % 60;
}

static void choose_minutes(dial_t *dial, finger_t finger)
{
    if (!dial->on_minutes) {
        dial->on_minutes = true;
        dial->sector = -1;
    }
    find_sector(dial, finger);
    dial->aimed = dial->aimed / 60 * 60 + dial->sector * SLOT_STEP;
}

void dial_press(dial_t *dial, finger_t finger)
{
    dial->on_minutes = false;
    dial->sector = -1;
    dial->start = dial->rest = finger;
    // Un cadran que l'utilisateur ne voit pas encore ne règle rien : c'est toujours le geste qui l'ouvre.
    dial->moving = dial->on_hours = dial->seen;
    float radius = find_radius(dial, finger);
    if (!dial->seen || radius < DIAL_CENTER) {
        return;
    }
    if (radius < DIAL_MINUTES) {
        choose_hour(dial, finger);
    } else {
        choose_minutes(dial, finger);
    }
    dial->kept = dial->aimed;
}

// Le doigt traverse des heures qu'il ne vise pas, d'où qu'il parte : une heure n'est choisie que s'il s'y attarde.
void dial_move(dial_t *dial, finger_t finger)
{
    dial->moving = dial->moving || !is_within(finger, dial->start, DIAL_START);
    if (!dial->moving) {
        return;
    }
    if (!is_within(finger, dial->rest, DIAL_REST)) {
        dial->rest = finger;
    }
    float radius = find_radius(dial, finger);
    dial->on_hours = dial->on_hours || radius < DIAL_MINUTES;
    if (radius < DIAL_CENTER || !dial->on_hours) {
        return;
    }
    if (dial->on_minutes || radius >= DIAL_MINUTES) {
        choose_minutes(dial, finger);
    } else if (finger.ms - dial->rest.ms >= DIAL_REST_MS) {
        choose_hour(dial, finger);
    }
}

void dial_lift(dial_t *dial)
{
    dial->aimed = dial->kept; // Une heure visée mais jamais dessinée est oubliée (SAI-02).
}

int dial_aimed(const dial_t *dial)
{
    return dial->drawn == MINUTE_NONE ? dial->kept : dial->aimed;
}

void dial_seen(dial_t *dial)
{
    dial->seen = dial->drawn != MINUTE_NONE;
}

sector_t dial_area(void)
{
    return (sector_t){0, DIAL_EDGE, 0, 2 * (float)M_PI};
}
