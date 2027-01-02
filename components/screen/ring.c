// SPDX-License-Identifier: MPL-2.0
// L'anneau de 12 heures (AFF-10) : le matin à l'intérieur du trait, l'après-midi à l'extérieur.
#include <math.h>
#include <stdio.h>

#include "lanes.h"
#include "layout.h"
#include "zones.h"

#define RADIANS_PER_MINUTE (2 * (float)M_PI / HALF_DAY)

typedef struct {
    int low, high; // Rayons entre lesquels se dessinent les plages.
} depth_t;

static depth_t half_depth(bool afternoon)
{
    const int inner = RING_RADIUS - RING_GAP - MORNING_DEPTH, below = RING_RADIUS - RING_GAP,
              above = RING_RADIUS + RING_GAP;
    if (!afternoon) {
        return (depth_t){inner, below};
    }
    // Dehors, le tour est plus long : la plage est plus fine, et une heure garde la même surface.
    return (depth_t){above, lroundf(sqrtf(above * above + below * below - inner * inner))};
}

// Un morceau de plage, en minutes depuis le haut.
typedef struct {
    int inner, outer;
    float from, to;
    bool open_start, open_end; // Sans bord de ce côté : la plage continue.
} piece_t;

static piece_t find_piece(const part_t *part, bool afternoon)
{
    depth_t depth = half_depth(afternoon);
    int width = (depth.high - depth.low - LANE_GAP * (part->lanes - 1)) / part->lanes;
    int shift = part->lane * (width + LANE_GAP);
    int inner = afternoon ? depth.low + shift : depth.high - shift - width;
    return (piece_t){.inner = inner, .outer = inner + width, .from = part->span.start, .to = part->span.end,
                     .open_start = part->crosses && afternoon, .open_end = part->crosses && !afternoon};
}

// Midi et minuit sont au même endroit du cercle. Sans ce blanc, une plage de minuit et une autre de midi n'en feraient
// qu'une.
static void leave_midnight_gap(piece_t *piece, const part_t *parts, int count, int slot, bool afternoon)
{
    for (int i = 0; i < count; i++) {
        if (parts[i].slot == slot) {
            continue;
        }
        if (!afternoon && parts[i].span.end == HALF_DAY) {
            piece->from = fmaxf(piece->from, MIDNIGHT_GAP);
        } else if (afternoon && parts[i].span.start == 0) {
            piece->to = fminf(piece->to, HALF_DAY - MIDNIGHT_GAP);
        }
    }
}

static void paint_piece(page_t *page, point_t center, piece_t piece, ink_t ink)
{
    paint_sector(page, center, (sector_t){piece.inner, piece.outer, piece.from * RADIANS_PER_MINUTE,
                                          piece.to * RADIANS_PER_MINUTE}, ink);
}

static piece_t inside(piece_t piece)
{
    int edge = piece.outer - piece.inner < THIN_DEPTH ? THIN_OUTLINE : OUTLINE;
    float minutes = edge / (RADIANS_PER_MINUTE * (piece.inner + piece.outer) / 2);
    return (piece_t){.inner = piece.inner + edge, .outer = piece.outer - edge,
                     .from = piece.from + (piece.open_start ? 0 : minutes),
                     .to = piece.to - (piece.open_end ? 0 : minutes)};
}

static const part_t *find_part(const part_t *parts, int count, int slot)
{
    for (int i = 0; i < count; i++) {
        if (parts[i].slot == slot) {
            return &parts[i];
        }
    }
    return NULL;
}

// Les deux demi-journées. L'après-midi est à l'indice 1.
typedef struct {
    int count[2];
    part_t parts[2][SLOT_MAX];
} halves_t;

static void draw_slot(page_t *page, point_t center, const halves_t *halves, int slot, bool active)
{
    const part_t *morning = find_part(halves->parts[0], halves->count[0], slot);
    const part_t *afternoon = find_part(halves->parts[1], halves->count[1], slot);
    piece_t pieces[3];
    int count = 0;
    if (morning) {
        pieces[count] = find_piece(morning, false);
        leave_midnight_gap(&pieces[count++], halves->parts[0], halves->count[0], slot, false);
    }
    if (afternoon) {
        pieces[count] = find_piece(afternoon, true);
        leave_midnight_gap(&pieces[count++], halves->parts[1], halves->count[1], slot, true);
    }
    // À midi, la plage contre le trait le traverse : les deux morceaux ne font qu'une forme. Les autres qui passent midi
    // restent ouvertes des deux côtés.
    if (morning && afternoon && !morning->lane && !afternoon->lane) {
        pieces[count++] = (piece_t){.inner = pieces[0].inner, .outer = pieces[1].outer,
                                    .from = -NOON_HALF_WIDTH, .to = NOON_HALF_WIDTH};
    }
    // Tout le contour en noir, puis tout l'intérieur en blanc.
    for (int i = 0; i < count; i++) {
        paint_piece(page, center, pieces[i], PAINT_BLACK);
    }
    for (int i = 0; i < count && !active; i++) {
        paint_piece(page, center, inside(pieces[i]), PAINT_WHITE);
    }
}

// La place que prennent les plages près de cette heure, à partir du trait. 0 s'il n'y en a pas.
static int covered_depth(const part_t *parts, int count, bool afternoon, int hour)
{
    int depth = 0;
    for (int i = 0; i < count; i++) {
        // Le début et la fin de la demi-journée sont au même endroit du cercle.
        for (int minute = hour * 60 - HALF_DAY; minute <= hour * 60 + HALF_DAY; minute += HALF_DAY) {
            if (minute > parts[i].span.start - NUMBER_NEAR && minute < parts[i].span.end + NUMBER_NEAR) {
                piece_t piece = find_piece(&parts[i], afternoon);
                int reach = afternoon ? piece.outer - RING_RADIUS : RING_RADIUS - piece.inner;
                depth = reach > depth ? reach : depth;
            }
        }
    }
    return depth;
}

static void draw_hours(page_t *page, int center_y, const part_t *parts, int count, bool afternoon)
{
    int side = afternoon ? 1 : -1;
    for (int hour = 0; hour < 12; hour++) {
        int depth = covered_depth(parts, count, afternoon, hour);
        float angle = hour * 60 * RADIANS_PER_MINUTE, dx = sinf(angle), dy = -cosf(angle);
        // 0 et 6 à l'intérieur, 15 et 21 à l'extérieur. En face d'un chiffre, il n'y a pas de petit trait : « 15 »
        // paraîtrait négatif.
        if (hour % 6 == (afternoon ? 3 : 0)) {
            char text[16];
            int radius = RING_RADIUS + side * (depth + NUMBER_GAP);
            snprintf(text, sizeof(text), "%d", afternoon ? hour + 12 : hour);
            paint_text(page, &font_small, text, lroundf(RING_X + dx * radius),
                       lroundf(center_y + dy * radius) - font_small.cap_height / 2, ALIGN_CENTER, PAINT_BLACK);
        } else if (hour % 3 && !depth) {
            for (int i = 0; i < TICK_LENGTH; i++) {
                int radius = RING_RADIUS + side * i;
                paint_rect(page, (rect_t){lroundf(RING_X + dx * radius) - TICK_WIDTH / 2,
                                          lroundf(center_y + dy * radius) - TICK_WIDTH / 2, TICK_WIDTH, TICK_WIDTH},
                           PAINT_BLACK);
            }
        }
    }
}

void draw_ring(const view_t *view, page_t *page, int center_y)
{
    const point_t center = {RING_X, center_y};
    halves_t halves;
    paint_ring(page, center, RING_RADIUS + RING_THICKNESS / 2, RING_THICKNESS);
    for (int half = 0; half < 2; half++) {
        halves.count[half] = find_parts(&view->program, view->order, half, halves.parts[half]);
        draw_hours(page, center_y, halves.parts[half], halves.count[half], half);
    }
    for (int i = 0; i < view->program.count; i++) {
        int slot = view->order[i];
        draw_slot(page, center, &halves, slot, slot_is_active(&view->program, slot, view->shown_day));
    }
}
