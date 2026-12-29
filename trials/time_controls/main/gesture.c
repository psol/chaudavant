// SPDX-License-Identifier: MPL-2.0
#include "gesture.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265f

// Réglages internes.
#define REVERSAL (120 * PI / 180)       // Au-delà, le doigt rebrousse chemin, il ne tourne pas.
#define SECTOR (30 * PI / 180)
#define SECTOR_HYSTERESIS (4 * PI / 180)
#define RING_HYSTERESIS_PX 12
#define POINT_SPACING_PX 6
#define HEADING_PX 24                   // Longueur du trait qui dit si le doigt tire ou tourne.
#define STRAIGHT_MIN_PX 5               // Écart toléré pour une ligne droite,
#define STRAIGHT_RATIO 0.06f            // ou cette part de sa longueur.
#define PULL_RATIO 0.3f
#define LONGEST_ARC_PX 85               // Au-delà, un arc du cadran n'est plus pris pour une droite.
#define SPEED_SMOOTHING 0.4f            // Poids du dernier segment.
#define SLOWEST_GAIN 0.15f
#define FASTEST_GAIN 6
#define POPUP_START_PX 30               // Déplacement minimal pour agir.
#define POPUP_REST_PX 20                // Le doigt reste au même endroit s'il bouge moins.
#define WHEEL_FINE_STEPS 6
#define WHEEL_COARSE_MINUTES 30

static float wrap_angle(float angle)
{
    return remainderf(angle, 2 * PI);
}

static int wrap_day(int minutes)
{
    minutes %= DAY_MINUTES;
    return minutes < 0 ? minutes + DAY_MINUTES : minutes;
}

void dial_begin(dial_t *dial, float x, float y, int value)
{
    memset(dial, 0, sizeof(*dial));
    dial->start_x = x;
    dial->start_y = y;
    dial->exact = value;
    dial->value = value;
}

void dial_move(dial_t *dial, const gesture_settings_t *settings, float x, float y,
               int64_t at_us)
{
    if (!dial->engaged) {
        if (hypotf(x - dial->start_x, y - dial->start_y) >= settings->neutral_px) {
            dial->engaged = true;
            dial->anchor_x = x;
            dial->anchor_y = y;
            dial->anchor_us = at_us;
        }
        return;
    }
    float dx = x - dial->anchor_x, dy = y - dial->anchor_y;
    if (hypotf(dx, dy) < settings->segment_px) {
        return;
    }
    float heading = atan2f(dy, dx);
    float turn = dial->has_heading ? wrap_angle(heading - dial->heading) : 0;
    dial->has_heading = true;
    dial->heading = heading;
    dial->anchor_x = x;
    dial->anchor_y = y;
    float seconds = fmaxf((at_us - dial->anchor_us) / 1e6f, 0.001f);
    dial->anchor_us = at_us;
    if (fabsf(turn) > REVERSAL) {
        return;
    }
    // L'axe y descend : un angle qui augmente tourne dans le sens des aiguilles.
    dial->turn_speed += SPEED_SMOOTHING * (turn / (2 * PI) / seconds - dial->turn_speed);
    // À un tour par seconde, les deux réglages se valent.
    float gain = dial->turn_speed * dial->turn_speed;
    gain = settings->speed_counts ? fminf(fmaxf(gain, SLOWEST_GAIN), FASTEST_GAIN) : 1;
    dial->exact += turn / (2 * PI) * settings->turn_minutes * gain;
    // Tant que l'arrondi ne change pas de cran, une heure hors du pas reste telle quelle.
    if (fabsf(dial->exact - dial->value) >= settings->step_minutes / 2.0f) {
        int rounded = lroundf(dial->exact / settings->step_minutes) * settings->step_minutes;
        dial->value = wrap_day(rounded);
        dial->exact += dial->value - rounded;
    }
}

void trace_begin(trace_t *trace, const rings_t *rings, int value)
{
    *trace = (trace_t){.rings = rings, .sector = -1, .value = value};
}

static float center_distance(const trace_t *trace, float x, float y)
{
    return hypotf(x - trace->rings->center_x, y - trace->rings->center_y);
}

// Retient le trait, un point tous les quelques pixels. S'il est trop long, on oublie le début.
static void add_point(trace_t *trace, float x, float y)
{
    if (trace->count) {
        const trace_point_t *last = &trace->points[trace->count - 1];
        if (hypotf(x - last->x, y - last->y) < POINT_SPACING_PX) {
            return;
        }
    }
    if (trace->count == TRACE_POINTS) {
        trace->count--;
        memmove(trace->points, trace->points + 1, trace->count * sizeof(trace->points[0]));
    }
    trace->points[trace->count++] = (trace_point_t){x, y, trace->value / 60};
}

// Écart entre la droite qui va du point `first` au dernier et les points du trait. Rend la somme
// des carrés ; `worst` reçoit le plus grand écart et `length` la longueur de la droite.
static float line_error(const trace_t *trace, int first, float *worst, float *length)
{
    const trace_point_t *from = &trace->points[first], *to = &trace->points[trace->count - 1];
    float dx = to->x - from->x, dy = to->y - from->y;
    float sum = 0;
    *length = fmaxf(hypotf(dx, dy), 1);
    *worst = 0;
    for (int i = first + 1; i < trace->count - 1; i++) {
        float px = trace->points[i].x - from->x, py = trace->points[i].y - from->y;
        float along = fminf(fmaxf((px * dx + py * dy) / (*length * *length), 0), 1);
        float error = hypotf(px - along * dx, py - along * dy);
        *worst = fmaxf(*worst, error);
        sum += error * error;
    }
    return sum;
}

// Rend le point où le doigt a cessé de tourner pour tirer droit. Avant ce point, le trait reste à
// la même distance du centre ; après, il suit une droite. On garde la coupure la plus fidèle.
static int find_corner(const trace_t *trace)
{
    float worst, length, lowest = INFINITY, sum = 0, squares = 0;
    int corner = 0;
    line_error(trace, 0, &worst, &length);
    if (worst <= fmaxf(STRAIGHT_MIN_PX, STRAIGHT_RATIO * length)) {
        return 0;  // Droit dès le départ : le doigt n'a pas tourné.
    }
    for (int i = 0; i < trace->count - 1; i++) {
        float turned = i ? squares - sum * sum / i : 0;
        float error = turned + line_error(trace, i, &worst, &length);
        if (error < lowest) {
            lowest = error;
            corner = i;
        }
        float distance = center_distance(trace, trace->points[i].x, trace->points[i].y);
        sum += distance;
        squares += distance * distance;
    }
    return corner;
}

// En tirant droit, le doigt a pu passer sur les heures voisines avant de quitter l'anneau.
// L'heure voulue est celle du départ de la ligne droite.
static void restore_hour(trace_t *trace)
{
    if (trace->count < 2) {
        return;
    }
    int corner = find_corner(trace);
    float worst, length, nearest = INFINITY, farthest = 0;
    line_error(trace, corner, &worst, &length);
    for (int i = corner; i < trace->count; i++) {
        float distance = center_distance(trace, trace->points[i].x, trace->points[i].y);
        nearest = fminf(nearest, distance);
        farthest = fmaxf(farthest, distance);
    }
    // Un arc court paraît droit aussi, mais il reste à la même distance du centre.
    if (length > LONGEST_ARC_PX || farthest - nearest > length * PULL_RATIO) {
        trace->value = trace->points[corner].hour * 60 + trace->value % 60;
    }
}

// Vrai si le doigt s'éloigne ou se rapproche du centre plus qu'il ne tourne autour.
static bool is_radial(const trace_t *trace, float x, float y)
{
    for (int i = trace->count - 1; i >= 0; i--) {
        const trace_point_t *point = &trace->points[i];
        float length = hypotf(x - point->x, y - point->y);
        if (length >= HEADING_PX) {
            return fabsf(center_distance(trace, x, y) -
                         center_distance(trace, point->x, point->y)) > length / 2;
        }
    }
    return false;
}

static bool is_on_start_ring(const trace_t *trace, float distance)
{
    int hours_px = trace->rings->hours_px;
    return trace->afternoon ? distance > hours_px - RING_HYSTERESIS_PX
                            : distance < hours_px + RING_HYSTERESIS_PX &&
                                  distance > trace->rings->center_px;
}

void trace_move(trace_t *trace, float x, float y)
{
    const rings_t *rings = trace->rings;
    float distance = center_distance(trace, x, y);
    if (trace->state == TRACE_START) {
        if (distance < rings->center_px) {
            return;
        }
        trace->state = distance < rings->minutes_px ? TRACE_HOUR : TRACE_MINUTES;
        trace->afternoon = distance >= rings->hours_px;
    } else if (trace->state != TRACE_MINUTES) {
        if (trace->state == TRACE_HOUR && !is_on_start_ring(trace, distance) &&
            is_radial(trace, x, y)) {
            trace->state = TRACE_FROZEN;
        }
        bool on_minutes = distance >= rings->minutes_px;
        if (on_minutes || trace->state == TRACE_FROZEN) {
            add_point(trace, x, y);
            restore_hour(trace);
        }
        if (on_minutes) {
            trace->state = TRACE_MINUTES;
            trace->sector = -1;
        }
    }
    if (trace->state == TRACE_FROZEN || distance < rings->center_px) {
        return;
    }
    float angle = atan2f(x - rings->center_x, rings->center_y - y);  // 0 en haut, sens horaire.
    if (trace->sector < 0 || fabsf(wrap_angle(angle - trace->sector * SECTOR)) >=
                                 SECTOR / 2 + SECTOR_HYSTERESIS) {
        trace->sector = ((int)lroundf(angle / SECTOR) + 12) % 12;
        if (trace->state == TRACE_MINUTES) {
            trace->value = trace->value / 60 * 60 + trace->sector * 5;
        } else {
            trace->value = (trace->sector + (trace->afternoon ? 12 : 0)) * 60 + trace->value % 60;
        }
    }
    if (trace->state == TRACE_HOUR) {
        add_point(trace, x, y);
    }
}

int wheel_move(int value, int direction, int repeats, int step_minutes)
{
    int step = repeats < WHEEL_FINE_STEPS ? step_minutes : WHEEL_COARSE_MINUTES;
    int next = direction > 0 ? value / step + 1 : (value + step - 1) / step - 1;
    return wrap_day(next * step);
}

void popup_begin(popup_t *popup, const rings_t *rings, int pause_ms, float x, float y, int value)
{
    *popup = (popup_t){.rings = rings, .pause_ms = pause_ms, .start_x = x, .start_y = y,
                       .steady_hour = -1, .sector = -1, .value = value};
}

static float find_angle(const rings_t *rings, float x, float y)
{
    return atan2f(x - rings->center_x, rings->center_y - y);  // 0 en haut, sens horaire.
}

static int find_sector(float angle)
{
    return ((int)lroundf(angle / SECTOR) + 12) % 12;
}

static bool is_near_sector(float angle, int sector)
{
    return fabsf(wrap_angle(angle - sector * SECTOR)) < SECTOR / 2 + SECTOR_HYSTERESIS;
}

static void choose_hour(popup_t *popup, float distance, int64_t at_us)
{
    const rings_t *rings = popup->rings;
    float angle = find_angle(rings, popup->x, popup->y);
    int hour = popup->value / 60;
    // Près d'une limite, un tremblement ne change pas l'heure déjà choisie.
    int limit = rings->hours_px + (hour < 12 ? 1 : -1) * RING_HYSTERESIS_PX / 2;
    if (popup->hour_chosen && (distance >= limit) == (hour >= 12) &&
        is_near_sector(angle, hour % 12)) {
        if (at_us - popup->hour_us >= popup->pause_ms * 1000) {
            popup->steady_hour = hour;
        }
        return;
    }
    hour = find_sector(angle) + (distance >= rings->hours_px ? 12 : 0);
    popup->value = hour * 60 + popup->value % 60;
    popup->hour_chosen = true;
    popup->hour_us = at_us;
}

void popup_move(popup_t *popup, float x, float y, int64_t at_us)
{
    const rings_t *rings = popup->rings;
    popup->x = x;
    popup->y = y;
    if (!popup->moved) {
        popup->moved = hypotf(x - popup->start_x, y - popup->start_y) >= POPUP_START_PX;
        if (!popup->moved) {
            return;
        }
    }
    if (!popup->rest_us || hypotf(x - popup->rest_x, y - popup->rest_y) > POPUP_REST_PX) {
        popup->rest_x = x;
        popup->rest_y = y;
        popup->rest_us = at_us;
    }
    float distance = hypotf(x - rings->center_x, y - rings->center_y);
    popup->crossed_hours = popup->crossed_hours || distance < rings->minutes_px;
    if (!popup->on_minutes && popup->crossed_hours && distance >= rings->minutes_px) {
        popup->on_minutes = true;
        // En repartant, le doigt a pu effleurer une heure voisine : on garde celle qu'il a tenue.
        if (popup->steady_hour >= 0) {
            popup->value = popup->steady_hour * 60 + popup->value % 60;
        }
    }
    if (distance < rings->center_px) {
        return;
    }
    if (popup->on_minutes) {
        float angle = find_angle(rings, x, y);
        if (popup->sector < 0 || !is_near_sector(angle, popup->sector)) {
            popup->sector = find_sector(angle);
            popup->value = popup->value / 60 * 60 + popup->sector * 5;
        }
    } else if (popup->crossed_hours && at_us - popup->rest_us >= popup->pause_ms * 1000) {
        choose_hour(popup, distance, at_us);
    }
}

void popup_end(popup_t *popup)
{
    float distance = hypotf(popup->x - popup->rings->center_x, popup->y - popup->rings->center_y);
    if (popup->moved && popup->crossed_hours && !popup->on_minutes && !popup->hour_chosen &&
        distance >= popup->rings->center_px) {
        choose_hour(popup, distance, 0);
    }
}
