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
#define RING_RADIUS 198
#define RING_INSIDE 40        // Épaisseur d'une plage du matin. Le soir s'en déduit.
#define RING_GAP 6            // Blanc entre le trait et les plages.
#define RING_Y_AROUND 440     // Plages au-dessus et au-dessous de l'anneau.
#define RING_Y_BELOW 318      // Toutes les plages au-dessous.
// Milieu du dessin dans l'image du logo, qui réserve de la place aux autres états.
#define CAT_MIDDLE_X 109
#define CAT_MIDDLE_Y 100
#define ALERT_HEIGHT 128      // Le chat sans le nom : la cause du problème prend sa place.
#define ALERT_MIDDLE_X 103    // Entre le milieu du dessin et le chat, plus lourd que la prise.
#define LANE_GAP 4            // Blanc entre deux plages qui se chevauchent.

#define WORDS_Y 616           // Haut du premier nom, dans la version à mots soulignés.
#define WORDS_PITCH 104
#define WEEK_Y 864            // Centre des petits anneaux.
#define BAND_HEIGHT 96        // Bandeau de message.
#define BAND_MARGIN 20

// Feuille ouverte à la molette. L'anneau monte et les noms des plages laissent leur place.
#define RING_Y_SHEET 286
#define SHEET_Y 532
#define SHEET_ROW_Y 690       // Milieu de la première ligne.
#define SHEET_PITCH 74

const char *const slot_names[MAX_SLOTS] = {"Tigre", "Glacier", "Objectif",
                                              "Long", "Musique", "Balai"};
// Une semaine d'essai : aujourd'hui est toujours le mardi 29 décembre.
const char *const day_names[DAY_COUNT] = {"Aujourd'hui", "Demain", "Jeudi", "Vendredi",
                                          "Samedi", "Dimanche", "Lundi"};
static const char *const short_names[DAY_COUNT] = {"mar.", "mer.", "jeu.", "ven.", "sam.", "dim.",
                                                   "lun."};

// QR code d'essai, une ligne par nombre. Il mène au site du projet : le serveur web n'existe pas encore.
#define CODE_SIZE 25
static const uint32_t code_rows[CODE_SIZE] = {
    0x1fdb87f, 0x104e441, 0x1758c5d, 0x1743a5d, 0x174645d, 0x1054d41, 0x1fd557f,
    0x9000, 0x146f325, 0xc0536b, 0x7ea78d, 0x1f95708, 0x1ef5261, 0x5b63,
    0x1bf92cd, 0x7234b8, 0x18643f2, 0x14911, 0x1fde951, 0x1048711, 0x174fff1,
    0x1749096, 0x1751d3b, 0x104b1b0, 0x1fd1d49,
};

static int ring_y;  // Centre de l'anneau, choisi à chaque dessin.
static target_t targets[MAX_TARGETS];
static int target_count;

static void add_target(target_kind_t kind, epd_rect_t rect, int day, int slot)
{
    if (target_count < MAX_TARGETS) {
        targets[target_count++] = (target_t){.kind = kind, .rect = rect, .day = day, .slot = slot};
    }
}

static void add_sector_target(target_kind_t kind, sector_t sector, int day, int slot)
{
    if (target_count < MAX_TARGETS) {
        targets[target_count++] = (target_t){.kind = kind, .is_sector = true, .sector = sector,
                                             .day = day, .slot = slot};
    }
}

static int distance_to_rect(epd_rect_t rect, int x, int y)
{
    int dx = x < rect.x ? rect.x - x : x >= rect.x + rect.w ? x - rect.x - rect.w + 1 : 0;
    int dy = y < rect.y ? rect.y - y : y >= rect.y + rect.h ? y - rect.y - rect.h + 1 : 0;
    return dx > dy ? dx : dy;
}

static int distance_to_sector(sector_t sector, int x, int y)
{
    int down = sector.above ? ring_y - y : y - ring_y;
    float radius = hypotf(x - RING_X, down), angle = atan2f(x - RING_X, down);
    float across = fmaxf(sector.inner - radius, radius - sector.outer);
    float along = fmaxf(sector.from - angle, angle - sector.to) * radius;
    return ceilf(fmaxf(0, fmaxf(across, along)));
}

target_t view_find_target(int x, int y)
{
    target_t best = {0};
    int best_distance = TOUCH_MARGIN + 1;
    for (int i = 0; i < target_count; i++) {
        int distance = targets[i].is_sector ? distance_to_sector(targets[i].sector, x, y)
                                            : distance_to_rect(targets[i].rect, x, y);
        if (distance < best_distance) {
            best = targets[i];
            best_distance = distance;
        }
    }
    return best;
}

// Nombre de plages placées au-dessus de l'anneau.
static int count_above(const view_t *view)
{
    return view->trial.choice == CHOICE_AROUND ? (view->plan.count + 1) / 2 : 0;
}

static bool is_above(const view_t *view, int slot)
{
    int order[MAX_SLOTS], place = 0;
    plan_order(&view->plan, view->day, order);
    while (order[place] != slot) {
        place++;
    }
    return place < count_above(view);
}

epd_rect_t view_content(const view_t *view)
{
    if (is_above(view, view->slot)) {
        return (epd_rect_t){0, 0, paint_width(), ring_y + 40};
    }
    int top = ring_y + (view->trial.choice == CHOICE_AROUND ? 24 : 44);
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

bool view_planned_on(const view_t *view, const plan_t *plan)
{
    for (int slot = 0; slot < plan->count; slot++) {
        if (plan_is_running(plan, slot, view->trial.clock)) {
            return true;
        }
    }
    return false;
}

void view_format_time(char *text, int size, int minutes)
{
    snprintf(text, size, "%d:%02d", minutes / 60, minutes % 60);
}

// Haut de l'écran ------------------------------------------------------------------------

// Rien ne réagit au toucher en veille, ni quand la prise est inaccessible, sauf « Réessayer ». Les signes
// d'action disparaissent alors, ceux de l'état restent (AFF-04, AFF-05).
static bool is_blocked(const view_t *view)
{
    return view->asleep || view->sync == SYNC_FAILED;
}

// En veille, seul le bandeau de la prise inaccessible reste, sans bouton.
static notice_t shown_notice(const view_t *view)
{
    return view->asleep ? view->sync == SYNC_FAILED ? NOTICE_PLUG : NOTICE_NONE : view->notice;
}

static bool has_band(const view_t *view)
{
    return !view->sheet_open && (view->message[0] || shown_notice(view));
}

static void draw_battery(int percent)
{
    const int width = 30, height = 16, tip = 3, x = paint_width() - MARGIN - width - tip;
    paint_box((epd_rect_t){x, TITLE_Y, width, height}, 3, 2);
    paint_fill((epd_rect_t){x + width, TITLE_Y + 5, tip, height - 10}, true);
    paint_fill((epd_rect_t){x + 4, TITLE_Y + 4, (width - 8) * percent / 100, height - 8}, true);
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
static void choose_lanes(place_t *places, const int *order, int count)
{
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < count; i++) {
            place_t *place = &places[order[i]];
            if (place->crosses == pass) {
                continue;
            }
            place->lane = 0;
            for (bool taken = true; taken;) {
                taken = false;
                for (int j = 0; j < count; j++) {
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
    int order[MAX_SLOTS], low = evening ? half_day : 0, high = low + half_day;
    plan_order(plan, day, order);
    memset(places, 0, MAX_SLOTS * sizeof(places[0]));
    for (int slot = 0; slot < plan->count; slot++) {
        span_t span = plan_span(plan, day, slot);
        places[slot] = (place_t){.crosses = span.start < half_day && span.end > half_day};
        span.start = span.start < low ? low : span.start;
        span.end = span.end > high ? high : span.end;
        if (span.end > span.start) {
            places[slot].span = span;
        }
    }
    choose_lanes(places, order, plan->count);
    // Les plages liées par des chevauchements ont la même épaisseur.
    for (int i = 0; i < plan->count;) {
        int end = places[order[i]].span.end, lanes = places[order[i]].lane + 1, next = i + 1;
        for (; next < plan->count && places[order[next]].span.start < end; next++) {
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
        paint_arc(RING_X, ring_y, pieces[i].inner, pieces[i].outer, pieces[i].from, pieces[i].to,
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
            paint_arc(RING_X, ring_y, piece.inner + edge, piece.outer - edge, from, to, false);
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

// La place que prennent les plages près de cette heure, à partir du trait. 0 s'il n'y en a pas : une plage voisine,
// plus loin sur le cercle, ne compte pas.
static int covered_depth(const place_t *places, bool evening, int hour)
{
    const int near = 25;
    int depth = 0;
    for (int slot = 0; slot < MAX_SLOTS; slot++) {
        span_t span = places[slot].span;
        for (int turn = -half_day; span.start < span.end && turn <= half_day; turn += half_day) {
            if (hour * 60 + turn > span.start - near && hour * 60 + turn < span.end + near) {
                piece_t piece = find_piece(&places[slot], evening);
                int reach = evening ? piece.outer - RING_RADIUS : RING_RADIUS - piece.inner;
                depth = reach > depth ? reach : depth;
            }
        }
    }
    return depth;
}

static void draw_hours(const place_t *places, bool evening)
{
    int side = evening ? 1 : -1;
    for (int hour = evening ? 12 : 0, last = hour + 12; hour < last; hour++) {
        int depth = covered_depth(places, evening, hour);
        float angle = hour % 12 * (float)M_PI / 6, dx = sinf(angle), dy = -cosf(angle);
        // Le matin s'écrit en haut et en bas, l'après-midi à gauche et à droite. En face d'un chiffre, il n'y a pas
        // de petit trait : « 15 » paraîtrait négatif.
        if (hour % 6 == (evening ? 3 : 0)) {
            char text[16];
            int radius = RING_RADIUS + side * (depth + 18);
            snprintf(text, sizeof(text), "%d", hour);
            paint_text(&font_small, text, lroundf(RING_X + dx * radius),
                       lroundf(ring_y + dy * radius) - font_small.cap_height / 2, ALIGN_CENTER,
                       true);
        } else if (hour % 3 && !depth) {
            for (int i = 0; i < 10; i++) {
                int radius = RING_RADIUS + side * i;
                paint_fill((epd_rect_t){lroundf(RING_X + dx * radius) - 1,
                                        lroundf(ring_y + dy * radius) - 1, 3, 3}, true);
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

// Disque noir avec trois points : le changement n'est pas encore dans la prise.
static void draw_waiting(int x, int y, int radius)
{
    paint_disc(x, y, radius, true);
    for (int i = -1; i <= 1; i++) {
        paint_disc(x + i * 11, y, 4, false);
    }
}

// Prise de courant cochée, ou en attente. Les mesures viennent de specs/images/plug-ok.svg.
static void draw_plug(const char *text, bool done)
{
    int x = RING_X, y = ring_y - 32;
    paint_box((epd_rect_t){x - 61, y - 53, 107, 107}, 21, 7);
    paint_ring(x - 8, y, 35, 7);
    paint_disc(x - 20, y + 2, 6, true);
    paint_disc(x + 4, y + 2, 6, true);
    paint_disc(x + 42, y + 44, 29, false);
    (done ? draw_done : draw_waiting)(x + 42, y + 44, 23);
    paint_text(&font_medium, text, RING_X, ring_y + 52, ALIGN_CENTER, true);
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
                paint_text(font, text, x, ring_y - font->cap_height / 2, ALIGN_LEFT, true);
                x += paint_text_width(font, text);
            } else {
                width += paint_text_width(font, text);
            }
        }
        x = RING_X - width / 2;
    }
}

// Le chat « Problème », avec sa cause dessous si le bandeau ne la dit pas.
static void draw_alert(const char *cause, const char *detail)
{
    int y = cause ? ring_y - 98 : ring_y - 65;
    paint_bits(cat_bits[CAT_ALERT], CAT_WIDTH, ALERT_HEIGHT, RING_X - ALERT_MIDDLE_X, y);
    if (cause) {
        paint_text(&font_small, cause, RING_X, ring_y + 52, ALIGN_CENTER, true);
        paint_text(&font_small, detail, RING_X, ring_y + 80, ALIGN_CENTER, true);
    }
}

// Du plus prioritaire au moins prioritaire, voir specs/screen_design.md.
static void draw_state(const view_t *view)
{
    static const char *const confirmed[] = {
        [CONFIRM_SAVED] = "Enregistré", [CONFIRM_ANSWERS] = "La prise répond",
        [CONFIRM_ON] = "Prise allumée", [CONFIRM_OFF] = "Prise éteinte",
    };
    bool pending = (view->sync == SYNC_WAITING || view->sync == SYNC_SENDING) && !view->only_reads;
    bool low_battery = view->trial.battery <= LOW_BATTERY;
    if (low_battery && (view->asleep || view->sync == SYNC_FAILED)) {
        draw_alert("Batterie faible", "à recharger");
    } else if (view->sync == SYNC_FAILED) {
        draw_alert(NULL, NULL);  // La cause est dans le bandeau.
    } else if (pending) {
        draw_plug(view->sync == SYNC_WAITING ? "Modifié" : "Enregistrement…", false);
    } else if (view->confirm) {
        draw_plug(confirmed[view->confirm], true);
    } else if (!view->asleep) {
        draw_clock(view->trial.clock);
        if (!view->trial.time_checked) {
            paint_text(&font_small, "non vérifiée", RING_X, ring_y + 52, ALIGN_CENTER, true);
        }
    } else if (!view->trial.time_checked) {
        draw_alert("Heure non vérifiée", "depuis hier");
    } else {
        paint_bits(cat_bits[CAT_MAIN], CAT_WIDTH, CAT_HEIGHT, RING_X - CAT_MIDDLE_X, ring_y - CAT_MIDDLE_Y);
    }
}

static void draw_center(const view_t *view, const plan_t *plan)
{
    if (!view->editing) {
        draw_state(view);
        return;
    }
    if (view->dial_open) {
        return;  // Le cadran dit déjà l'heure, et si l'on règle le début ou la fin.
    }
    char time[16];
    span_t span = plan->slots[view->slot];
    view_format_time(time, sizeof(time), view->editing_end ? span.end : span.start);
    const char *action = view->editing_end ? "finit à" : "commence à";
    paint_text(&font_medium, slot_names[view->slot], RING_X, ring_y - 106, ALIGN_CENTER, true);
    paint_text(&font_small, action, RING_X, ring_y - 72, ALIGN_CENTER, true);
    paint_text(&font_huge, time, RING_X, ring_y - 38, ALIGN_CENTER, true);
}

static void draw_ring(const view_t *view, const plan_t *plan)
{
    place_t places[2][MAX_SLOTS];  // Le matin, puis l'après-midi.
    find_places(plan, view->day, false, places[0]);
    find_places(plan, view->day, true, places[1]);
    paint_ring(RING_X, ring_y, RING_RADIUS + 2, 5);
    draw_hours(places[0], false);
    draw_hours(places[1], true);
    for (int slot = 0; slot < plan->count; slot++) {
        draw_slot(&places[0][slot], &places[1][slot], plan_is_active(plan, view->day, slot));
    }
    draw_center(view, plan);
}

// Choix des plages -----------------------------------------------------------------------

static bool is_edited(const view_t *view, int slot, bool is_end)
{
    return view->editing && view->slot == slot && view->editing_end == is_end;
}

// Mots soulignés : une grille de trois colonnes, ou de deux pour quatre plages. ---------------

// Une heure réglable est soulignée de points. Pendant son réglage, elle passe en noir.
static void draw_word_time(const char *text, int x, int y, bool edited, bool locked)
{
    const font_t *font = &font_small;
    int width = paint_text_width(font, text);
    if (edited) {
        paint_solid((epd_rect_t){x - 6, y - 9, width + 12, font->cap_height + 18}, 6);
    }
    paint_text(font, text, x, y, ALIGN_LEFT, !edited);
    for (int dot = x; !edited && !locked && dot < x + width - 2; dot += 7) {
        paint_fill((epd_rect_t){dot, y + font->cap_height + 7, 3, 3}, true);
    }
}

static void draw_words(const view_t *view, const plan_t *plan, const int *order, bool locked)
{
    int columns = plan->count == 4 ? 2 : 3, step = columns == 2 ? 262 : 169;
    for (int i = 0; i < plan->count; i++) {
        int slot = order[i], x = MARGIN + i % columns * step, y = WORDS_Y + i / columns * WORDS_PITCH;
        const font_t *font = &font_medium;
        paint_text(font, slot_names[slot], x, y, ALIGN_LEFT, true);
        if (!locked) {
            add_target(TARGET_TOGGLE, (epd_rect_t){x - 8, y - 18, step - 8, 60}, view->day, slot);
        }
        if (!plan_is_active(plan, view->day, slot)) {
            continue;
        }
        paint_solid((epd_rect_t){x, y + font->cap_height + 10, paint_text_width(font, slot_names[slot]),
                                 5}, 2);
        span_t span = plan_span(plan, view->day, slot);
        char start[16], end[16];
        view_format_time(start, sizeof(start), span.start);
        view_format_time(end, sizeof(end), span.end);
        int time_y = y + font->cap_height + 31, middle = x + paint_text_width(&font_small, start) + 10;
        int end_x = middle + paint_text_width(&font_small, "à") + 10;
        draw_word_time(start, x, time_y, is_edited(view, slot, false), locked);
        paint_text(&font_small, "à", middle, time_y, ALIGN_LEFT, true);
        draw_word_time(end, end_x, time_y, is_edited(view, slot, true), locked);
        if (!locked) {
            int split = middle + 6, top = y + 42, height = 46;
            add_target(TARGET_START, (epd_rect_t){x - 8, top, split - x + 8, height}, 0, slot);
            add_target(TARGET_END, (epd_rect_t){split, top, x + step - 16 - split, height}, 0, slot);
        }
    }
}

// Arcs : les noms suivent des cercles de même centre que l'anneau. ----------------------------

#define DEGREE ((float)M_PI / 180)

// Les angles partent du haut ou du bas de l'anneau, positifs vers la droite. paint_arc compte en minutes,
// depuis le haut et dans le sens horaire.
static void draw_sector(sector_t sector, bool black)
{
    const float minutes = half_day / (2 * (float)M_PI);
    float from = sector.from * minutes, to = sector.to * minutes;
    if (!sector.above) {
        float left = from;
        from = half_day / 2 - to;
        to = half_day / 2 - left;
    }
    paint_arc(RING_X, ring_y, sector.inner, sector.outer, from, to, black);
}

// paint_text_arc écrit en bas d'un cercle. Avec un rayon et un angle négatifs, il écrit en haut.
static void draw_arc_text(const font_t *font, const char *text, bool above, float radius, float angle,
                          float scale, align_t align, bool black)
{
    int side = above ? -1 : 1;
    paint_text_arc(font, text, RING_X, ring_y, side * radius, side * angle, scale, align, black);
}

static void draw_arc_time(int minutes, bool above, float radius, float angle, bool is_end, bool edited,
                          bool locked)
{
    const float scale = 22.0f / ARC_TIME_SIZE;
    char text[16];
    view_format_time(text, sizeof(text), minutes);
    float width = paint_text_width(&font_arc_time, text) * scale / radius;
    float from = is_end ? angle : angle - width;
    if (edited) {
        draw_sector((sector_t){radius - 16, radius + 16, from - 5 / radius, from + width + 5 / radius, above},
                    true);
    }
    draw_arc_text(&font_arc_time, text, above, radius, angle, scale, is_end ? ALIGN_LEFT : ALIGN_RIGHT,
                  !edited);
    // Les points sont toujours sous l'heure : du côté de l'anneau si elle est au-dessus.
    int side = above ? -1 : 1;
    float line = radius + side * 17;
    for (float dot = from + 1 / radius; !edited && !locked && dot < from + width - 2 / radius;
         dot += 7 / radius) {
        paint_fill((epd_rect_t){lroundf(RING_X + line * sinf(dot)) - 1,
                                lroundf(ring_y + side * line * cosf(dot)) - 1, 3, 3}, true);
    }
}

typedef struct {
    bool above;
    float angle, step;       // Milieu et largeur de la place.
    float line, name, time;  // Rayons du trait, du milieu du nom et du milieu des heures.
    float half;              // Demi-longueur du trait, en radians.
} block_t;

static void draw_arc_slot(const view_t *view, const plan_t *plan, int slot, const block_t *block, bool locked)
{
    bool active = plan_is_active(plan, view->day, slot), above = block->above;
    float angle = block->angle, from = angle - block->step / 2, to = angle + block->step / 2;
    float name_size = plan->count > 4 ? 24 : 26;
    // Le trait a l'épaisseur de l'anneau. Seule une plage choisie en a un.
    if (active) {
        draw_sector((sector_t){block->line - 2.5f, block->line + 2.5f, angle - block->half,
                               angle + block->half, above}, true);
    }
    draw_arc_text(active ? &font_arc_chosen : &font_arc_name, slot_names[slot], above, block->name, angle,
                  name_size / ARC_NAME_SIZE, ALIGN_CENTER, true);
    float split = (block->name + block->time) / 2 + 1, inner = block->name - 34;
    if (!locked) {
        add_sector_target(TARGET_TOGGLE, (sector_t){inner, split, from, to, above}, view->day, slot);
    }
    if (!active) {
        return;
    }
    // Le tiret est au centre : chaque heure a sa moitié de la zone.
    span_t span = plan_span(plan, view->day, slot);
    float radius = block->time, gap = 11 / radius, dash = 4.5f / radius;
    draw_arc_time(span.start, above, radius, angle - gap, false, is_edited(view, slot, false), locked);
    draw_arc_time(span.end, above, radius, angle + gap, true, is_edited(view, slot, true), locked);
    draw_sector((sector_t){radius - 1, radius + 1, angle - dash, angle + dash, above}, true);
    if (!locked) {
        add_sector_target(TARGET_START, (sector_t){split, split + 48, from, angle, above}, 0, slot);
        add_sector_target(TARGET_END, (sector_t){split, split + 48, angle, to, above}, 0, slot);
    }
}

// Les premières plages au-dessus de l'anneau, les suivantes au-dessous. L'anneau sépare les deux rangées :
// on sait à quel nom va chaque trait. Le trait est toujours du côté de l'anneau, les heures à l'extérieur.
static void draw_around(const view_t *view, const plan_t *plan, const int *order, bool locked)
{
    // Trois plages dans une rangée : celle du milieu laisse la place au 12 ou au 18.
    int count = plan->count, first = count_above(view);
    float line = count > 4 ? 280 : 266, step = (count > 4 ? 29 : 38) * DEGREE;
    for (int i = 0; i < count; i++) {
        bool above = i < first;
        int place = above ? i : i - first, in_row = above ? first : count - first;
        // Au-dessus, le nom s'écarte un peu : le bas du « g » va vers le trait, et les points vers le nom.
        block_t block = {.above = above, .angle = (place - (in_row - 1) / 2.0f) * step, .step = step,
                         .line = line, .name = line + (above ? 27 : 25), .time = line + (above ? 67 : 57),
                         .half = (count > 4 ? 47 : 56) / line};
        draw_arc_slot(view, plan, order[i], &block, locked);
    }
}

// Toutes les plages au-dessous de l'anneau. Le trait souligne le nom : au-dessus, il semblerait souligner
// la plage de la rangée précédente.
static void draw_below(const view_t *view, const plan_t *plan, const int *order, bool locked)
{
    // Trois plages tiennent sur un arc. Au-delà, il en faut deux.
    int count = plan->count, first = count == 3 ? 3 : (count + 1) / 2;
    float step = (count == 3 ? 25 : count == 4 ? 30 : 22) * DEGREE;
    float scale = (count > 4 ? 24.0f : 26.0f) / ARC_NAME_SIZE;
    for (int i = 0; i < count; i++) {
        bool below = i >= first;
        int place = below ? i - first : i, in_row = below ? count - first : first;
        float radius = count == 3 ? 374 : below ? 420 : 322;
        int width = paint_text_width(&font_arc_chosen, slot_names[order[i]]);
        block_t block = {.angle = (place - (in_row - 1) / 2.0f) * step, .step = step, .line = radius + 34,
                         .name = radius + 12, .time = radius + 58, .half = width * scale / 2 / (radius + 34)};
        draw_arc_slot(view, plan, order[i], &block, locked);
    }
}

static void draw_choice(const view_t *view, const plan_t *plan)
{
    int order[MAX_SLOTS];
    bool locked = is_blocked(view) || (view->day == 0 && !view->trial.today);
    // Pendant un réglage, l'ordre d'avant reste : le nom ne bouge pas sous le doigt.
    plan_order(&view->plan, view->day, order);
    if (view->trial.choice == CHOICE_WORDS) {
        draw_words(view, plan, order, locked);
    } else {
        (view->trial.choice == CHOICE_AROUND ? draw_around : draw_below)(view, plan, order, locked);
    }
}

static void draw_week(const view_t *view, const plan_t *plan, int week_y, int bottom)
{
    const int half = DAY_END / 2, radius = 19, step = 72;
    for (int day = 0; day < DAY_COUNT; day++) {
        int x = MARGIN + 30 + day * step;
        schedule_t schedule = plan_union(plan, day);
        for (int i = 0; i < schedule.count; i++) {
            span_t span = schedule.spans[i];
            if (span.start < half) {
                paint_arc(x, week_y, radius - 10, radius - 1, span.start,
                          span.end < half ? span.end : half, true);
            }
            if (span.end > half) {
                int from = span.start > half ? span.start - half : 0;
                paint_arc(x, week_y, radius + 1, radius + 7, from, span.end - half, true);
            }
        }
        paint_ring(x, week_y, radius + 1, 3);
        paint_text(&font_small, short_names[day], x, week_y + 42, ALIGN_CENTER, true);
        if (day == view->day) {
            int width = paint_text_width(&font_small, short_names[day]);
            paint_solid((epd_rect_t){x - width / 2, week_y + 42 + font_small.cap_height + 10, width, 5}, 2);
        }
        int top = week_y - 30;
        if (!is_blocked(view)) {
            add_target(TARGET_DAY, (epd_rect_t){x - step / 2, top, step, bottom - top}, day, 0);
        }
    }
}

// Bandeau, en bas (AFF-14) ----------------------------------------------------------------

// Un mot en gras dans un cadre arrondi, à droite d'une ligne.
static epd_rect_t draw_frame(const char *text, int middle)
{
    const int height = 54, padding = 14, thickness = 4;
    int width = paint_text_width(&font_button, text) + 2 * (padding + thickness);
    epd_rect_t frame = {paint_width() - BAND_MARGIN - width, middle - height / 2, width, height};
    paint_box(frame, RADIUS, thickness);
    paint_label(&font_button, text, frame, true);
    return frame;
}

static void draw_button(const char *text, target_kind_t kind)
{
    int top = paint_height() - BAND_HEIGHT;
    epd_rect_t frame = draw_frame(text, top + BAND_HEIGHT / 2 + 3);
    add_target(kind, (epd_rect_t){frame.x - 8, top, paint_width() - frame.x + 8, BAND_HEIGHT}, 0, 0);
}

// Un changement qui allume ou éteint la prise tout de suite (SAI-11).
static void draw_message(const view_t *view, int middle)
{
    int y = middle - font_medium.cap_height / 2;
    paint_disc(MARGIN + 20, middle, 20, true);
    paint_text(&font_medium, "!", MARGIN + 20, y, ALIGN_CENTER, false);
    paint_text(&font_medium, view->message, MARGIN + 54, y, ALIGN_LEFT, true);
    draw_button("Annuler", TARGET_UNDO);
}

// Une situation, et ce que l'on peut y faire (AFF-04).
static void draw_notice(const view_t *view, notice_t notice, int middle)
{
    char text[TEXT_SIZE], time[16];
    const char *action = "Réessayer";
    view_format_time(time, sizeof(time), view->trial.clock);
    if (notice == NOTICE_PLUG) {
        snprintf(text, sizeof(text), "Prise inaccessible depuis %s", time);
    } else if (notice == NOTICE_TIME) {
        snprintf(text, sizeof(text), "Heure non vérifiée depuis hier");
    } else {
        snprintf(text, sizeof(text), "Batterie faible, à recharger");
        action = NULL;  // Rien à toucher : il faut brancher le contrôleur.
    }
    bool busy = view->trying && !view->asleep;
    paint_text(&font_notice, busy ? "Essai en cours…" : text, BAND_MARGIN, middle - font_notice.cap_height / 2, ALIGN_LEFT,
               true);
    if (action && !busy && !view->asleep) {
        draw_button(action, TARGET_RETRY);
    }
}

static void draw_band(const view_t *view)
{
    int top = paint_height() - BAND_HEIGHT, middle = top + BAND_HEIGHT / 2 + 3;
    paint_fill((epd_rect_t){0, top, paint_width(), BAND_HEIGHT}, false);
    paint_fill((epd_rect_t){0, top, paint_width(), 6}, true);
    if (view->message[0]) {
        draw_message(view, middle);
    } else {
        draw_notice(view, shown_notice(view), middle);
    }
    // Après le bouton : à distance égale, la première zone gagne.
    add_target(TARGET_BAND, (epd_rect_t){0, top, paint_width(), BAND_HEIGHT}, 0, 0);
}

// Feuille ---------------------------------------------------------------------------------

// Une ligne : un texte et son bouton. Un bouton grisé ne réagit pas. L'écran est en noir et blanc : le gris
// est un damier.
static void draw_row(int row, const char *text, const char *action, target_kind_t kind, bool enabled)
{
    int middle = SHEET_ROW_Y + row * SHEET_PITCH;
    paint_text(&font_notice, text, BAND_MARGIN, middle - font_notice.cap_height / 2, ALIGN_LEFT, true);
    if (!action) {
        return;
    }
    epd_rect_t frame = draw_frame(action, middle);
    if (enabled) {
        add_target(kind, (epd_rect_t){frame.x - 8, middle - SHEET_PITCH / 2, paint_width() - frame.x + 8,
                                      SHEET_PITCH}, 0, 0);
        return;
    }
    for (int y = frame.y; y < frame.y + frame.h; y++) {
        for (int x = frame.x + (frame.x + y) % 2; x < frame.x + frame.w; x += 2) {
            paint_fill((epd_rect_t){x, y, 1, 1}, false);
        }
    }
}

// « Manuellement » : l'état contredit la programmation, par le bouton de la prise ou par la feuille.
static void draw_plug_row(const view_t *view, int row)
{
    bool planned = view_planned_on(view, &view->applied), wanted = view_planned_on(view, &view->plan);
    const char *text, *action = NULL;
    if (view->sync == SYNC_FAILED) {
        text = view->trying ? "Essai en cours…" : "Prise inaccessible";
        draw_row(row, text, view->trying ? NULL : "Réessayer", TARGET_RETRY, true);
        return;
    }
    if (view->trying == TRY_SWITCH) {
        text = view->plug_on ? "Extinction en cours…" : "Allumage en cours…";
    } else if (wanted != planned && wanted != view->plug_on) {
        text = wanted ? "La prise va s'allumer" : "La prise va s'éteindre";
    } else if (view->plug_on) {
        text = planned ? "Prise allumée" : "Prise allumée manuellement";
        action = "Éteindre";
    } else {
        text = planned ? "Prise éteinte manuellement" : "Prise éteinte";
        action = planned ? "Rallumer" : "Allumer 1 h";
    }
    draw_row(row, text, action, TARGET_SWITCH, true);
}

static void draw_code(void)
{
    const int module = 9, top = SHEET_Y + 90, left = (paint_width() - CODE_SIZE * module) / 2;
    paint_text(&font_medium, "Saisie sur téléphone", paint_width() / 2, SHEET_Y + 36, ALIGN_CENTER, true);
    for (int y = 0; y < CODE_SIZE; y++) {
        for (int x = 0; x < CODE_SIZE; x++) {
            if (code_rows[y] >> (CODE_SIZE - 1 - x) & 1) {
                paint_fill((epd_rect_t){left + x * module, top + y * module, module, module}, true);
            }
        }
    }
    paint_text(&font_small, "Molette vers le bas pour finir", paint_width() / 2, 910, ALIGN_CENTER, true);
}

static void draw_sheet(const view_t *view, const plan_t *plan)
{
    bool usable = !is_blocked(view);
    paint_fill((epd_rect_t){0, SHEET_Y, paint_width(), paint_height() - SHEET_Y}, false);
    paint_fill((epd_rect_t){0, SHEET_Y, paint_width(), 6}, true);
    if (view->sheet_code) {
        draw_code();
        return;
    }
    draw_week(view, plan, SHEET_Y + 48, SHEET_ROW_Y - SHEET_PITCH / 2);
    draw_row(0, view->undo_text, "Annuler", TARGET_UNDO, usable && view->undo_text[0]);
    draw_row(1, view->redo_text, "Rétablir", TARGET_REDO, usable && view->redo_text[0]);
    draw_plug_row(view, 2);
    draw_row(3, "Saisie sur téléphone", "QR code", TARGET_CODE, true);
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
    paint_text(&font_medium, view->editing_end ? "Fin" : "Début", x, y - 22, ALIGN_CENTER, true);
    paint_text(&font_small, slot_names[view->slot], x, y + 12, ALIGN_CENTER, true);
}

// Page de l'essai ------------------------------------------------------------------------

static void describe_option(const trial_t *trial, int option, const char **name, char *value)
{
    static const char *const names[OPTION_COUNT] = {
        "Choix des plages", "Nombre de plages", "Réglage de l'heure", "Plages de départ", "Attente avant l'envoi",
        "Agir sur aujourd'hui", "Heure simulée", "Prise", "Heure du contrôleur", "Batterie",
        "Rythme du cadran", "Trait très rapide",
    };
    char time[16];
    const char *text = time;
    *name = names[option];
    view_format_time(time, sizeof(time), trial->clock);
    switch (option) {
    case 0: text = trial->choice == CHOICE_WORDS    ? "mots soulignés"
                   : trial->choice == CHOICE_AROUND ? "autour de l'anneau"
                                                    : "sous l'anneau"; break;
    case 1: snprintf(time, sizeof(time), "%d", trial->slot_count); break;
    case 2: text = trial->control == CONTROL_DIAL ? "cadran" : "Curve Dial"; break;
    case 3: text = trial->slot_set ? "qui se chevauchent" : "séparées"; break;
    case 4:
        snprintf(time, sizeof(time), trial->delay_s ? "%d s" : "aucune", trial->delay_s);
        break;
    case 5: text = trial->today ? "oui" : "non"; break;
    case 6: break;
    case 7: text = trial->plug == PLUG_ANSWERS       ? "répond"
                   : trial->plug == PLUG_UNREACHABLE ? "inaccessible"
                                                     : "allumée ou éteinte à la main"; break;
    case 8: text = trial->time_checked ? "vérifiée" : "non vérifiée"; break;
    case 9: snprintf(time, sizeof(time), "%d %%", trial->battery); break;
    case 10: text = trial->paced ? "avec la file" : "sans file"; break;
    default: text = trial->keeps_flick ? "garde l'heure visée" : "abandonné"; break;
    }
    snprintf(value, TEXT_SIZE, "%s", text);
}

static void draw_menu(const view_t *view)
{
    const int top = 80, height = 59;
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
    paint_text(&font_small, "Appuyer sur la molette pour revenir.", MARGIN, 860, ALIGN_LEFT, true);
}

void view_compose(const view_t *view)
{
    paint_clear();
    target_count = 0;
    if (view->in_menu) {
        draw_menu(view);
        return;
    }
    ring_y = view->trial.choice == CHOICE_AROUND ? RING_Y_AROUND : RING_Y_BELOW;
    if (view->sheet_open) {
        ring_y = RING_Y_SHEET;
    }
    plan_t plan = view_shown_plan(view);
    const font_t *title = view->day ? &font_large : &font_medium;
    paint_text(title, day_names[view->day], MARGIN, TITLE_Y, ALIGN_LEFT, true);
    draw_battery(view->trial.battery);
    draw_ring(view, &plan);
    if (view->sheet_open) {
        draw_sheet(view, &plan);
        return;
    }
    draw_choice(view, &plan);
    draw_week(view, &plan, WEEK_Y, paint_height() - (has_band(view) ? BAND_HEIGHT : 0));
    if (has_band(view)) {
        draw_band(view);
    }
    if (view->dial_open) {
        draw_dial(view);
    }
}
