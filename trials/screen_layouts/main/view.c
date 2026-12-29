// SPDX-License-Identifier: MPL-2.0
#include "view.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "cat.h"

#define MARGIN 24
#define RADIUS 10
#define TOUCH_MARGIN 8        // On peut toucher un peu à côté.
#define MAX_TARGETS 40
#define TEXT_SIZE 96

#define TITLE_Y 24            // Haut du jour affiché et de la batterie.

// L'anneau : un tour fait 12 heures, le matin à l'intérieur du trait, l'après-midi à l'extérieur.
#define RING_X 270
#define RING_Y 318
#define RING_RADIUS 198
#define RING_INSIDE 40        // Épaisseur d'une plage du matin. Le soir s'en déduit.
#define RING_GAP 6            // Blanc entre le trait et les plages.
#define CAT_SHIFT 12          // Vers le bas : le nom, plus léger, s'approche du bord.
#define LANE_GAP 4            // Blanc entre deux plages qui se chevauchent.

#define LIST_Y 580
#define ROW_HEIGHT 60
#define WEEK_Y 852            // Centre des petits anneaux.
#define BAND_HEIGHT 96        // Bandeau de message.

const char *const slot_names[SLOT_COUNT] = {"Tigre", "Glacier", "Objectif", "Long"};
// Une semaine d'essai : aujourd'hui est toujours le mardi 29 décembre.
const char *const day_names[DAY_COUNT] = {"Aujourd'hui", "Demain", "Jeudi", "Vendredi",
                                          "Samedi", "Dimanche", "Lundi"};
static const char *const short_names[DAY_COUNT] = {"mar.", "mer.", "jeu.", "ven.", "sam.", "dim.",
                                                   "lun."};

static target_t targets[MAX_TARGETS];
static int target_count;

static void add_target(target_kind_t kind, epd_rect_t rect, int day, int slot)
{
    if (target_count < MAX_TARGETS) {
        targets[target_count++] = (target_t){kind, rect, day, slot};
    }
}

target_t view_find_target(int x, int y)
{
    target_t best = {0};
    int best_distance = TOUCH_MARGIN + 1;
    for (int i = 0; i < target_count; i++) {
        epd_rect_t rect = targets[i].rect;
        int dx = x < rect.x ? rect.x - x : x >= rect.x + rect.w ? x - rect.x - rect.w + 1 : 0;
        int dy = y < rect.y ? rect.y - y : y >= rect.y + rect.h ? y - rect.y - rect.h + 1 : 0;
        int distance = dx > dy ? dx : dy;
        if (distance < best_distance) {
            best = targets[i];
            best_distance = distance;
        }
    }
    return best;
}

epd_rect_t view_content(void)
{
    const int top = 362;
    return (epd_rect_t){0, top, paint_width(), paint_height() - top};
}

plan_t view_shown_plan(const view_t *view)
{
    plan_t plan = view->plan;
    if (view->editing) {
        span_t *span = &plan.slots[view->slot];
        int length = span->end - span->start;
        // S'il reste moins de 15 minutes, l'heure réglée pousse l'autre et la plage garde sa durée.
        // On part toujours des heures d'avant le geste : revenir en arrière remet donc l'autre en
        // place. Près de minuit, l'heure réglée s'arrête à 15 minutes de la limite.
        if (view->editing_end) {
            // À minuit, une fin veut dire 24:00.
            span->end = view->value ? view->value : DAY_END;
            span->end = span->end < SLOT_MIN ? SLOT_MIN : span->end;
            if (span->end - span->start < SLOT_MIN) {
                span->start = span->end > length ? span->end - length : 0;
            }
        } else {
            const int last = DAY_END - SLOT_MIN;
            span->start = view->value > last ? last : view->value;
            if (span->end - span->start < SLOT_MIN) {
                span->end = span->start + length < DAY_END ? span->start + length : DAY_END;
            }
        }
    }
    return plan;
}

void view_format_time(char *text, int size, int minutes)
{
    snprintf(text, size, "%d:%02d", minutes / 60, minutes % 60);
}

// Haut de l'écran ------------------------------------------------------------------------

static bool has_problem(const view_t *view)
{
    return view->sync == SYNC_FAILED || !view->trial.time_checked;
}

static void draw_battery(int percent)
{
    const int width = 30, height = 16, tip = 3, x = paint_width() - MARGIN - width - tip;
    paint_box((epd_rect_t){x, TITLE_Y, width, height}, 3, 2);
    paint_fill((epd_rect_t){x + width, TITLE_Y + 5, tip, height - 10}, true);
    paint_fill((epd_rect_t){x + 4, TITLE_Y + 4, (width - 8) * percent / 100, height - 8}, true);
}

// La cause du problème et son début (AFF-04). Sans problème, il n'y a rien à écrire.
static void draw_problem(const view_t *view)
{
    char text[TEXT_SIZE], time[16];
    bool plug = view->sync == SYNC_FAILED;
    int right = paint_width() - MARGIN - 46;
    view_format_time(time, sizeof(time), view->trial.clock);
    // Avec l'heure en plus, « depuis hier » toucherait le 12 quand une plage passe midi.
    snprintf(text, sizeof(text), "depuis %s", plug ? time : "hier");
    paint_text(&font_small, plug ? "Prise injoignable" : "Heure non vérifiée", right, TITLE_Y,
               ALIGN_RIGHT, true);
    paint_text(&font_small, text, right, TITLE_Y + 26, ALIGN_RIGHT, true);
}

// Anneau ---------------------------------------------------------------------------------

typedef struct {
    span_t span;
    int lane, lanes;  // Les plages qui se chevauchent se partagent l'épaisseur.
    bool crosses;     // La plage continue de l'autre côté de midi.
} place_t;

static const int half_day = DAY_END / 2;

static bool overlaps(span_t a, span_t b)
{
    return a.start < b.end && b.start < a.end;
}

// Une plage qui passe midi se place contre le trait, des deux côtés : elle peut alors le traverser.
static void choose_lanes(place_t *places, const int *order)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < SLOT_COUNT; i++) {
            place_t *place = &places[order[i]];
            if (place->crosses == pass) {
                continue;
            }
            place->lane = 0;
            for (bool taken = true; taken;) {
                taken = false;
                for (int j = 0; j < SLOT_COUNT; j++) {
                    const place_t *other = &places[order[j]];
                    bool placed = other->crosses > place->crosses ||
                                  (other->crosses == place->crosses && j < i);
                    taken = taken || (placed && other->lane == place->lane &&
                                      overlaps(other->span, place->span));
                }
                place->lane += taken;
            }
        }
    }
}

// La partie des plages qui tombe dans une demi-journée. Un chevauchement l'après-midi n'amincit donc
// pas la partie du matin. Une plage absente a une durée nulle.
static void find_places(const plan_t *plan, int day, bool evening, place_t *places)
{
    int order[SLOT_COUNT], low = evening ? half_day : 0, high = low + half_day;
    plan_order(plan, day, order, SLOT_COUNT);
    for (int slot = 0; slot < SLOT_COUNT; slot++) {
        span_t span = plan_span(plan, day, slot);
        places[slot] = (place_t){.crosses = span.start < half_day && span.end > half_day};
        span.start = span.start < low ? low : span.start;
        span.end = span.end > high ? high : span.end;
        if (span.end > span.start) {
            places[slot].span = span;
        }
    }
    choose_lanes(places, order);
    // Les plages liées par des chevauchements ont la même épaisseur.
    for (int i = 0; i < SLOT_COUNT;) {
        int end = places[order[i]].span.end, lanes = places[order[i]].lane + 1, next = i + 1;
        for (; next < SLOT_COUNT && places[order[next]].span.start < end; next++) {
            const place_t *place = &places[order[next]];
            end = place->span.end > end ? place->span.end : end;
            lanes = place->lane + 1 > lanes ? place->lane + 1 : lanes;
        }
        for (; i < next; i++) {
            places[order[i]].lanes = lanes;
        }
    }
}

// Dehors, le tour est plus long : la case est plus fine, et une heure garde la même surface.
static int outer_radius(void)
{
    const int inner = RING_RADIUS - RING_GAP - RING_INSIDE;
    const int below = RING_RADIUS - RING_GAP, above = RING_RADIUS + RING_GAP;
    return lroundf(sqrtf(above * above + below * below - inner * inner));
}

typedef struct {
    int inner, outer;
    float from, to;
    bool open_start, open_end;  // Sans bord de ce côté : la plage continue.
} piece_t;

static piece_t find_piece(const place_t *place, bool evening)
{
    int low = evening ? RING_RADIUS + RING_GAP : RING_RADIUS - RING_GAP - RING_INSIDE;
    int high = evening ? outer_radius() : RING_RADIUS - RING_GAP;
    int width = (high - low - LANE_GAP * (place->lanes - 1)) / place->lanes;
    int shift = place->lane * (width + LANE_GAP);
    int inner = evening ? low + shift : high - shift - width, from = place->span.start % half_day;
    return (piece_t){.inner = inner, .outer = inner + width, .from = from,
                     .to = from + place->span.end - place->span.start,
                     .open_start = place->crosses && evening,
                     .open_end = place->crosses && !evening};
}

// Dessine le contour en noir, puis l'intérieur en blanc.
static void draw_pieces(const piece_t *pieces, int count, bool active)
{
    for (int i = 0; i < count; i++) {
        paint_arc(RING_X, RING_Y, pieces[i].inner, pieces[i].outer, pieces[i].from, pieces[i].to,
                  true);
    }
    for (int i = 0; i < count && !active; i++) {
        piece_t piece = pieces[i];
        // Une plage très fine garde du blanc au milieu, sinon elle paraîtrait choisie.
        int edge = piece.outer - piece.inner < 10 ? 2 : 3;
        float minutes = edge * half_day / ((float)M_PI * (piece.inner + piece.outer));
        float from = piece.from + (piece.open_start ? 0 : minutes);
        float to = piece.to - (piece.open_end ? 0 : minutes);
        if (to > from) {
            paint_arc(RING_X, RING_Y, piece.inner + edge, piece.outer - edge, from, to, false);
        }
    }
}

static void draw_slot(const place_t *morning, const place_t *evening, bool active)
{
    piece_t pieces[3];
    int count = 0;
    if (morning->span.end > morning->span.start) {
        pieces[count++] = find_piece(morning, false);
    }
    if (evening->span.end > evening->span.start) {
        pieces[count++] = find_piece(evening, true);
    }
    // À midi, la plage traverse le trait : les deux moitiés ne font qu'une forme. Si deux plages
    // passent midi, seule la première est contre le trait. L'autre reste ouverte des deux côtés.
    if (morning->crosses && !morning->lane && !evening->lane) {
        const int half_width = 5;  // En minutes.
        pieces[count++] = (piece_t){.inner = pieces[0].inner, .outer = pieces[1].outer,
                                    .from = -half_width, .to = half_width};
    }
    draw_pieces(pieces, count, active);
}

// Vrai si une plage de cette demi-journée passe tout près de cette heure.
static bool is_covered(const place_t *places, int hour)
{
    const int near = 25;
    for (int slot = 0; slot < SLOT_COUNT; slot++) {
        span_t span = places[slot].span;
        for (int turn = -half_day; span.start < span.end && turn <= half_day; turn += half_day) {
            if (hour * 60 + turn > span.start - near && hour * 60 + turn < span.end + near) {
                return true;
            }
        }
    }
    return false;
}

static void draw_hours(const place_t *places, bool evening)
{
    int side = evening ? 1 : -1;
    for (int hour = evening ? 12 : 0, last = hour + 12; hour < last; hour++) {
        bool covered = is_covered(places, hour);
        float angle = hour % 12 * (float)M_PI / 6, dx = sinf(angle), dy = -cosf(angle);
        if (hour % 3 == 0) {
            char text[16];
            int depth = !covered ? 0 : evening ? outer_radius() - RING_RADIUS
                                               : RING_GAP + RING_INSIDE;
            int radius = RING_RADIUS + side * (depth + 18);
            snprintf(text, sizeof(text), "%d", hour);
            paint_text(&font_small, text, lroundf(RING_X + dx * radius),
                       lroundf(RING_Y + dy * radius) - font_small.cap_height / 2, ALIGN_CENTER,
                       true);
        } else if (!covered) {
            for (int i = 0; i < 10; i++) {
                int radius = RING_RADIUS + side * i;
                paint_fill((epd_rect_t){lroundf(RING_X + dx * radius) - 1,
                                        lroundf(RING_Y + dy * radius) - 1, 3, 3}, true);
            }
        }
    }
}

// Disque noir coché : le même signe dans le bandeau et sur la prise.
static void draw_done(int x, int y, int radius)
{
    paint_disc(x, y, radius, true);
    for (int i = 0; i < 24; i++) {
        int dx = i * 3 / 4 - 9, dy = i < 9 ? i * 3 / 4 : 6 - (i - 9) * 3 / 4;
        paint_fill((epd_rect_t){x + dx - 1, y + dy - 1, 4, 4}, false);
    }
}

// Prise de courant cochée. Les mesures viennent de specs/images/plug-ok.svg.
static void draw_confirm(confirm_t confirm)
{
    int x = RING_X, y = RING_Y - 10;
    paint_box((epd_rect_t){x - 61, y - 53, 107, 107}, 21, 7);
    paint_ring(x - 8, y, 35, 7);
    paint_disc(x - 20, y + 2, 6, true);
    paint_disc(x + 4, y + 2, 6, true);
    paint_disc(x + 42, y + 44, 29, false);
    draw_done(x + 42, y + 44, 23);
    paint_text(&font_medium, confirm == CONFIRM_UPDATED ? "Prise à jour" : "La prise répond", RING_X,
               392, ALIGN_CENTER, true);
}

// L'heure, dans le style du nom du logo : chaque caractère est plus gras que le précédent. Le zéro devant,
// comme dans 07:30, garde les cinq graisses : sans lui, la progression saute une étape.
static void draw_clock(int minutes)
{
    char time[16];
    snprintf(time, sizeof(time), "%02d:%02d", minutes / 60, minutes % 60);
    for (int pass = 0, x = 0, width = 0; pass < 2; pass++) {
        for (int i = 0; i < CLOCK_FONTS; i++) {
            const font_t *font = &font_clock[i];
            char text[2] = {time[i]};
            if (pass) {
                paint_text(font, text, x, RING_Y - font->cap_height / 2, ALIGN_LEFT, true);
                x += paint_text_width(font, text);
            } else {
                width += paint_text_width(font, text);
            }
        }
        x = RING_X - width / 2;
    }
}

static void draw_center(const view_t *view, const plan_t *plan)
{
    bool problem = has_problem(view);
    if (!view->editing && !problem && view->confirm) {
        draw_confirm(view->confirm);
        return;
    }
    if (!view->editing && !problem && !view->asleep) {
        draw_clock(view->trial.clock);
        return;
    }
    if (!view->editing) {
        cat_t cat = problem ? CAT_ALERT : CAT_MAIN;
        paint_bits(cat_bits[cat], CAT_WIDTH, CAT_HEIGHT, RING_X - CAT_WIDTH / 2,
                   RING_Y + CAT_SHIFT - CAT_HEIGHT / 2);
        return;
    }
    // Le cadran cache le bas de l'anneau : l'heure réglée s'écrit dans sa moitié haute.
    char time[16];
    span_t span = plan->slots[view->slot];
    view_format_time(time, sizeof(time), view->editing_end ? span.end : span.start);
    paint_text(&font_medium, slot_names[view->slot], RING_X, 212, ALIGN_CENTER, true);
    paint_text(&font_small, view->editing_end ? "finit à" : "commence à", RING_X, 246,
               ALIGN_CENTER, true);
    paint_text(&font_huge, time, RING_X, 280, ALIGN_CENTER, true);
}

static void draw_ring(const view_t *view, const plan_t *plan)
{
    place_t places[2][SLOT_COUNT];  // Le matin, puis l'après-midi.
    find_places(plan, view->day, false, places[0]);
    find_places(plan, view->day, true, places[1]);
    paint_ring(RING_X, RING_Y, RING_RADIUS + 2, 5);
    draw_hours(places[0], false);
    draw_hours(places[1], true);
    for (int slot = 0; slot < SLOT_COUNT; slot++) {
        draw_slot(&places[0][slot], &places[1][slot], plan_is_active(plan, view->day, slot));
    }
    draw_center(view, plan);
}

// Liste des plages -----------------------------------------------------------------------

static void draw_circled(int x, int y, int width)
{
    int left = x - 14, right = x + width + 14, middle = y + font_plain.cap_height / 2;
    int top = middle - 25, bottom = middle + 25;
    paint_stroke((point_t){left + 30, top + 3}, (point_t){left - 6, top + 8},
                 (point_t){left - 6, bottom}, (point_t){left + 34, bottom}, 2);
    paint_stroke((point_t){left + 34, bottom}, (point_t){left + 60, bottom + 1},
                 (point_t){right - 60, bottom - 2}, (point_t){right - 30, bottom - 1}, 2);
    paint_stroke((point_t){right - 30, bottom - 1}, (point_t){right + 8, bottom - 4},
                 (point_t){right + 6, top - 1}, (point_t){right - 34, top}, 2);
    paint_stroke((point_t){right - 34, top}, (point_t){right - 60, top + 1},
                 (point_t){left + 40, top + 4}, (point_t){left + 14, top + 11}, 2);
}

static void draw_struck(int x, int y, int width)
{
    int middle = y + font_plain.cap_height / 2;
    paint_stroke((point_t){x - 10, middle + 4}, (point_t){x + width / 3, middle - 5},
                 (point_t){x + width * 2 / 3, middle + 6}, (point_t){x + width + 10, middle - 2},
                 2);
}

// Une heure réglable est soulignée de points. Pendant son réglage, elle passe en noir.
static void draw_time(const view_t *view, int right, int y, int slot, bool is_end, int minutes,
                      const font_t *font, bool locked)
{
    char text[16];
    const int width = 104;
    bool edited = view->editing && view->slot == slot && view->editing_end == is_end;
    view_format_time(text, sizeof(text), minutes);
    if (edited) {
        paint_solid((epd_rect_t){right - width + 6, y - 14, width + 2, ROW_HEIGHT - 8}, RADIUS);
    }
    paint_text(font, text, right, y, ALIGN_RIGHT, !edited);
    if (locked) {
        return;
    }
    for (int x = right - paint_text_width(font, text); !edited && x < right - 2; x += 7) {
        paint_fill((epd_rect_t){x, y + font->cap_height + 9, 3, 3}, true);
    }
    add_target(is_end ? TARGET_END : TARGET_START,
               (epd_rect_t){right - width, y - 18, width + 8, ROW_HEIGHT}, 0, slot);
}

static void draw_list(const view_t *view, const plan_t *plan)
{
    int order[SLOT_COUNT], x = MARGIN + 6, right = paint_width() - MARGIN;
    bool locked = view->day == 0 && !view->trial.today;
    // Pendant un réglage, l'ordre d'avant reste : la ligne ne bouge pas sous le doigt.
    plan_order(&view->plan, view->day, order, SLOT_COUNT);
    for (int i = 0; i < SLOT_COUNT; i++) {
        int slot = order[i], y = LIST_Y + i * ROW_HEIGHT + 18;
        bool active = plan_is_active(plan, view->day, slot);
        const font_t *font = &font_plain;
        span_t span = plan_span(plan, view->day, slot);
        int width = paint_text_width(font, slot_names[slot]);
        paint_text(font, slot_names[slot], x, y, ALIGN_LEFT, true);
        if (active && view->trial.choice == CHOICE_CIRCLE) {
            draw_circled(x, y, width);
        } else if (!active && view->trial.choice == CHOICE_STRIKE) {
            draw_struck(x, y, width);
        }
        if (!locked) {
            add_target(TARGET_TOGGLE, (epd_rect_t){0, y - 18, 280, ROW_HEIGHT}, view->day, slot);
        }
        // Le nom est déjà entouré : seules les heures passent en gras.
        const font_t *time_font = active ? &font_strong : &font_plain;
        draw_time(view, 390, y, slot, false, span.start, time_font, locked);
        paint_text(&font_small, "à", 408, y + font->cap_height - font_small.cap_height, ALIGN_CENTER,
                   true);
        draw_time(view, right, y, slot, true, span.end, time_font, locked);
    }
}

// Semaine --------------------------------------------------------------------------------

static void draw_week(const view_t *view, const plan_t *plan)
{
    const int half = DAY_END / 2, radius = 19, step = 72;
    int bottom = paint_height() - (view->message[0] ? BAND_HEIGHT : 0);
    for (int day = 0; day < DAY_COUNT; day++) {
        int x = MARGIN + 30 + day * step;
        schedule_t schedule = plan_union(plan, day);
        for (int i = 0; i < schedule.count; i++) {
            span_t span = schedule.spans[i];
            if (span.start < half) {
                paint_arc(x, WEEK_Y, radius - 10, radius - 1, span.start,
                          span.end < half ? span.end : half, true);
            }
            if (span.end > half) {
                int from = span.start > half ? span.start - half : 0;
                paint_arc(x, WEEK_Y, radius + 1, radius + 7, from, span.end - half, true);
            }
        }
        paint_ring(x, WEEK_Y, radius + 1, 3);
        paint_text(&font_small, short_names[day], x, WEEK_Y + 42, ALIGN_CENTER, true);
        if (day == view->day) {
            paint_stroke((point_t){x - 24, WEEK_Y + 70}, (point_t){x - 8, WEEK_Y + 68},
                         (point_t){x + 8, WEEK_Y + 70}, (point_t){x + 24, WEEK_Y + 68}, 2);
        }
        int top = WEEK_Y - 30;
        add_target(TARGET_DAY, (epd_rect_t){x - step / 2, top, step, bottom - top}, day, 0);
    }
}

// Message temporaire, en bas (AFF-08) ----------------------------------------------------

static void draw_message(const view_t *view)
{
    int top = paint_height() - BAND_HEIGHT, middle = top + BAND_HEIGHT / 2 + 3;
    int y = middle - font_medium.cap_height / 2, right = paint_width() - MARGIN;
    paint_fill((epd_rect_t){0, top, paint_width(), BAND_HEIGHT}, false);
    paint_fill((epd_rect_t){0, top, paint_width(), 6}, true);
    if (view->can_undo) {
        draw_done(MARGIN + 20, middle, 20);
        int width = paint_text_width(&font_medium, "Annuler");
        paint_text(&font_medium, "Annuler", right, y, ALIGN_RIGHT, true);
        paint_fill((epd_rect_t){right - width, y + font_medium.cap_height + 7, width, 3}, true);
        add_target(TARGET_UNDO, (epd_rect_t){right - width - 20, top, width + 44, BAND_HEIGHT}, 0,
                   0);
    } else {
        paint_disc(MARGIN + 20, middle, 20, true);
        paint_text(&font_medium, "!", MARGIN + 20, y, ALIGN_CENTER, false);
    }
    paint_text(view->can_undo ? &font_medium : &font_small, view->message, MARGIN + 54, y,
               ALIGN_LEFT, true);
}

// Cadran ---------------------------------------------------------------------------------

// Même dessin que l'anneau : le matin à l'intérieur du trait, l'après-midi à l'extérieur, et la valeur
// choisie en noir comme une plage. Le bord n'est pas dessiné, seulement son fond blanc.
static void draw_choices(const rings_t *rings, const char *format, int first, int step, int inner,
                         int outer, int chosen)
{
    const int width = 26;  // Demi-largeur de la case, sur un tour de 720.
    for (int sector = 0; sector < 12; sector++) {
        char text[16];
        float angle = sector * (float)M_PI / 6, radius = (inner + outer) / 2.0f;
        if (sector == chosen) {
            paint_arc(rings->center_x, rings->center_y, inner, outer, sector * 60 - width,
                      sector * 60 + width, true);
        }
        snprintf(text, sizeof(text), format, first + sector * step);
        paint_text(&font_small, text, lroundf(rings->center_x + radius * sinf(angle)),
                   lroundf(rings->center_y - radius * cosf(angle)) - font_small.cap_height / 2,
                   ALIGN_CENTER, sector != chosen);
    }
}

static void draw_dial(const view_t *view)
{
    const rings_t *rings = &view->rings;
    const int line = 5, gap = RING_GAP;
    int x = rings->center_x, y = rings->center_y;
    span_t span = view_shown_plan(view).slots[view->slot];
    int value = (view->editing_end ? span.end : span.start) % DAY_END, hour = value / 60;
    paint_disc(x, y, DIAL_RADIUS + 8, false);
    paint_ring(x, y, rings->hours_px + 2, line);
    draw_choices(rings, "%d", 0, 1, rings->hours_px - gap - 42, rings->hours_px - gap,
                 hour < 12 ? hour : -1);
    draw_choices(rings, "%d", 12, 1, rings->hours_px + gap, rings->hours_px + gap + 36,
                 hour - 12);
    draw_choices(rings, "%02d", 0, 5, DIAL_RADIUS - line - gap - 36, DIAL_RADIUS - line - gap,
                 value % 60 / 5);
}

// Page de l'essai ------------------------------------------------------------------------

static void describe_option(const trial_t *trial, int option, const char **name, char *value)
{
    static const char *const names[OPTION_COUNT] = {
        "Choix d'une plage", "Réglage de l'heure", "Plages de départ", "Attente avant l'envoi",
        "Agir sur aujourd'hui", "Heure simulée", "Prise", "Heure du contrôleur",
    };
    char time[16];
    const char *text = time;
    *name = names[option];
    view_format_time(time, sizeof(time), trial->clock);
    switch (option) {
    case 0: text = trial->choice == CHOICE_CIRCLE ? "entourer" : "rayer"; break;
    case 1: text = trial->control == CONTROL_DIAL ? "cadran" : "Curve Dial"; break;
    case 2: text = trial->slot_set ? "qui se chevauchent" : "séparées"; break;
    case 3:
        snprintf(time, sizeof(time), trial->delay_s ? "%d s" : "aucune", trial->delay_s);
        break;
    case 4: text = trial->today ? "oui" : "non"; break;
    case 5: break;
    case 6: text = trial->plug_answers ? "répond" : "ne répond pas"; break;
    default: text = trial->time_checked ? "vérifiée" : "non vérifiée"; break;
    }
    snprintf(value, TEXT_SIZE, "%s", text);
}

static void draw_menu(const view_t *view)
{
    const int top = 80, height = 80;
    paint_text(&font_large, "Réglages de l'essai", MARGIN, 28, ALIGN_LEFT, true);
    for (int i = 0; i <= OPTION_COUNT; i++) {
        epd_rect_t rect = {MARGIN, top + i * height, paint_width() - 2 * MARGIN, height - 12};
        int y = rect.y + (rect.h - font_medium.cap_height) / 2;
        paint_box(rect, RADIUS, 2);
        if (i == OPTION_COUNT) {
            paint_label(&font_medium, "Recommencer du début", rect, true);
            add_target(TARGET_RESET, rect, 0, 0);
            break;
        }
        const char *name;
        char value[TEXT_SIZE];
        describe_option(&view->trial, i, &name, value);
        paint_text(&font_small, name, rect.x + 16, y + 3, ALIGN_LEFT, true);
        paint_text(&font_medium, value, rect.x + rect.w - 16, y, ALIGN_RIGHT, true);
        add_target(TARGET_OPTION, rect, 0, i);
    }
    paint_text(&font_small, "Appuyer sur la molette pour revenir.", MARGIN, 810, ALIGN_LEFT, true);
}

void view_compose(const view_t *view)
{
    paint_clear();
    target_count = 0;
    if (view->in_menu) {
        draw_menu(view);
        return;
    }
    plan_t plan = view_shown_plan(view);
    const font_t *title = view->day ? &font_large : &font_medium;
    paint_text(title, day_names[view->day], MARGIN, TITLE_Y, ALIGN_LEFT, true);
    draw_battery(82);
    if (has_problem(view)) {
        draw_problem(view);
    }
    draw_ring(view, &plan);
    draw_list(view, &plan);
    draw_week(view, &plan);
    if (view->message[0]) {
        draw_message(view);
    }
    if (view->dial_open) {
        draw_dial(view);
    }
}
