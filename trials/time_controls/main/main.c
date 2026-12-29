// SPDX-License-Identifier: MPL-2.0
//
// Firmware temporaire du ticket #9 : comparer des gestes qui règlent une heure. La molette
// change de contrôle, un appui sur la molette ouvre les réglages. Voir README.md.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "canvas.h"
#include "driver/gpio.h"
#include "epd.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gesture.h"
#include "touch.h"

// Réglages.
#define FAST EPD_MODE_6    // A2 : noir et blanc, 140 ms.
#define CLEAN EPD_MODE_GC16
#define CLEAN_DELAY_MS 300
#define DIAL_CLEAN_DELAY_MS 1000  // Laisse le temps de toucher les minutes après l'heure.
#define PIN_WHEEL_PREVIOUS GPIO_NUM_37
#define PIN_WHEEL_PRESS GPIO_NUM_38
#define PIN_WHEEL_NEXT GPIO_NUM_39
#define WHEEL_POLL_MS 15   // Deux lectures identiques valident un appui.
#define WHEEL_HOLD_MS 400    // Tenue plus longtemps, la molette répète,
#define WHEEL_REPEAT_MS 150  // à ce rythme.
#define WHEEL_IDLE_MS 1000   // Après ce repos, on affiche la durée et on nettoie.
#define FIRST_START (14 * 60)
#define FIRST_END (16 * 60)

typedef enum { CONTROL_POPUP, CONTROL_RINGS, CONTROL_CURVE, CONTROL_WHEEL, CONTROL_COUNT } control_t;
static const char *const titles[] = {
    "1/4 POSER - GLISSER - LACHER",
    "2/4 HEURE PUIS MINUTES",
    "3/4 TOURNER N IMPORTE OU",
    "4/4 TOUCHER PUIS MOLETTE",
};

// Les durées et rayons proposés tournent en boucle dans la page de réglages.
static int pause_ms = 100;
static int open_seconds = 2;
static gesture_settings_t settings = {
    .step_minutes = 5,
    .segment_px = 16,
    .neutral_px = 50,
    .turn_minutes = 60,
    .speed_counts = true,
};
static const struct {
    const char *name;
    int *value;
    int choices[4];
    bool pixels;  // Affiché en millimètres.
    const char *unit;
} options[] = {
    {"1/4 - PAUSE QUI CHOISIT L HEURE", &pause_ms, {60, 100, 150, 250}, false, "MS"},
    {"1/4 - CADRAN OUVERT APRES LE LACHER", &open_seconds, {1, 2, 3, 5}, false, "S"},
    {"PAS DU GESTE TOURNANT", &settings.step_minutes, {1, 5, 10, 15}, false, "MIN"},
    {"LISSAGE DU GESTE TOURNANT", &settings.segment_px, {8, 16, 24, 40}, true, "MM"},
    {"ZONE NEUTRE", &settings.neutral_px, {30, 50, 70, 100}, true, "MM"},
};
// Vitesses du geste tournant, choisies sur sa page. La troisième est celle du premier essai,
// la dernière est la préférée.
static const struct {
    const char *name;
    int turn_minutes;
    bool speed_counts;
} speeds[] = {
    {"1", 20, false}, {"2", 40, false}, {"3", 60, false},
    {"4", 120, false}, {"5", 180, false}, {"JS", 60, true},
};
#define SPEED_COUNT 6
static int speed = 5;

#define OPTION_COUNT (sizeof(options) / sizeof(options[0]))

// Une heure réglable, et sa place à l'écran.
typedef struct {
    const char *label;
    int value;
    int x, y;
} field_t;

static field_t fields[] = {
    {"TIGRE DEBUT", FIRST_START, 200, 275},
    {"TIGRE FIN", FIRST_END, 430, 275},
    {"LUCARNE DEBUT", FIRST_START, 500, 480},
    {"LUCARNE FIN", FIRST_END, 730, 480},
};
#define FIELD_COUNT 4
#define FIELD_SCALE 6
#define FIELD_MARGIN 30  // On peut toucher un peu à côté.

// À côté du cadran, il n'y a de place que pour une plage.
static field_t trace_fields[] = {
    {"TIGRE DEBUT", FIRST_START, 40, 84},
    {"TIGRE FIN", FIRST_END, 270, 84},
};
#define TRACE_FIELD_COUNT 2

// Le cadran. Les rayons laissent visibles les cercles qui séparent les anneaux.
static rings_t rings = {.center_px = 45, .hours_px = 112, .minutes_px = 170};
#define DIAL_RADIUS 228
#define DIAL_X 700  // Place du cadran fixe.
#define DIAL_Y 306
#define DIAL_MARGIN 20  // On peut toucher un peu hors du cadran.
#define LINE 3

static const epd_rect_t screen = {0, 0, EPD_WIDTH, EPD_HEIGHT};
static const epd_rect_t result_rect = {0, 38, EPD_WIDTH, 28};
static epd_rect_t readout_rects[] = {
    [CONTROL_POPUP] = {0, 0, 244, 100},  // Placée à côté du cadran, à son ouverture.
    [CONTROL_CURVE] = {270, 72, 420, 132},
    [CONTROL_WHEEL] = {270, 72, 420, 132},
    [CONTROL_RINGS] = {30, 220, 400, 132},
};

static control_t control;
static int selected;  // Sur le cadran : l'heure à régler.
static int marked;    // Et l'heure affichée en négatif.
static bool in_settings;
static bool failed;

// Zones dessinées pendant le geste, à nettoyer après.
static bool dirty;
static epd_rect_t dirty_rects[2];
static epd_rect_t dirty_dial;  // Largeur nulle : rien à nettoyer.
static int64_t lifted_us;

static void show(epd_rect_t rect, epd_mode_t mode)
{
    if (!rect.w) {
        return;
    }
    failed = failed || !canvas_show(rect, mode);
}

static int clamp(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static void wait_screen(void)
{
    failed = failed || !epd_wait_idle();
}

static void format_time(char *text, int size, int minutes)
{
    snprintf(text, size, "%2d:%02d", minutes / 60, minutes % 60);
}

// Pages ----------------------------------------------------------------------------------

static epd_rect_t field_rect(const field_t *field)
{
    return (epd_rect_t){field->x - 8, field->y - 8, 5 * 6 * FIELD_SCALE + 12, 58};
}

static void draw_field(const field_t *field, int value, bool framed)
{
    char text[24];
    format_time(text, sizeof(text), value);
    canvas_fill(field_rect(field), false);
    canvas_text(text, field->x, field->y, FIELD_SCALE);
    if (framed) {
        canvas_frame(field_rect(field), 4);
    }
}

static void draw_readout(const char *label, int value)
{
    char text[24];
    epd_rect_t rect = readout_rects[control];
    format_time(text, sizeof(text), value);
    canvas_fill(rect, false);
    if (control == CONTROL_POPUP) {
        canvas_frame(rect, 3);
        canvas_text(label, rect.x + (rect.w - canvas_text_width(label, 3)) / 2, rect.y + 9, 3);
        canvas_text(text, rect.x + (rect.w - canvas_text_width(text, 7)) / 2, rect.y + 40, 7);
        return;
    }
    canvas_text(label, rect.x + (rect.w - canvas_text_width(label, 4)) / 2, rect.y, 4);
    canvas_text(text, rect.x + (rect.w - canvas_text_width(text, 13)) / 2, rect.y + 38, 13);
}

// Écrit un nombre par secteur, comme sur une montre.
static void draw_numbers(const char *format, int first, int step, int radius, int scale)
{
    for (int sector = 0; sector < 12; sector++) {
        char text[24];
        float angle = sector * (float)M_PI / 6;
        snprintf(text, sizeof(text), format, first + sector * step);
        canvas_text(text, rings.center_x + radius * sinf(angle) - canvas_text_width(text, scale) / 2,
                    rings.center_y - radius * cosf(angle) - 7 * scale / 2, scale);
    }
}

// Inverse le secteur de l'heure ou des minutes.
static epd_rect_t invert_part(int value, bool minutes)
{
    int hour = value / 60;
    int inner = minutes ? rings.minutes_px : hour < 12 ? rings.center_px : rings.hours_px;
    int outer = minutes ? DIAL_RADIUS : hour < 12 ? rings.hours_px : rings.minutes_px;
    return canvas_invert_sector(rings.center_x, rings.center_y, inner, outer - LINE,
                                minutes ? value % 60 / 5 : hour % 12);
}

// Déplace la marque d'un secteur à l'autre, sous le doigt d'abord. Deux dessins simultanés ne
// doivent pas se recouvrir : des zones voisines partent ensemble.
static void move_mark(int value, bool minutes)
{
    epd_rect_t from = invert_part(marked, minutes);
    epd_rect_t to = invert_part(value, minutes);
    epd_rect_t both = epd_union(from, to);
    if (epd_overlap(from, to)) {
        show(both, FAST);
    } else {
        show(to, FAST);
        show(from, FAST);
    }
    dirty_dial = dirty_dial.w ? epd_union(dirty_dial, both) : both;
}

static void mark_value(int value)
{
    bool hour_changed = value / 60 != marked / 60;
    if (value % 60 != marked % 60) {
        move_mark(value, true);
        if (hour_changed) {
            wait_screen();
        }
    }
    if (hour_changed) {
        move_mark(value, false);
    }
    marked = value;
}

static void draw_dial_face(void)
{
    canvas_ring(rings.center_x, rings.center_y, DIAL_RADIUS, LINE);
    canvas_ring(rings.center_x, rings.center_y, rings.minutes_px, LINE);
    canvas_ring(rings.center_x, rings.center_y, rings.hours_px, LINE);
    canvas_ring(rings.center_x, rings.center_y, rings.center_px, LINE);
    draw_numbers("%d", 0, 1, 80, 3);
    draw_numbers("%d", 12, 1, 140, 4);
    draw_numbers("%02d", 0, 5, 198, 3);
}

static void draw_dial_marks(int value)
{
    marked = value;
    invert_part(marked, false);
    invert_part(marked, true);
}

static epd_rect_t speed_rect(int index)
{
    return (epd_rect_t){12 + index * 74, 462, 66, 60};
}

static void draw_speeds(void)
{
    char text[32];
    snprintf(text, sizeof(text), "%d MIN PAR TOUR", speeds[speed].turn_minutes);
    canvas_text(speeds[speed].speed_counts ? "SELON LA VITESSE" : text, 12, 432, 3);
    for (int i = 0; i < SPEED_COUNT; i++) {
        epd_rect_t rect = speed_rect(i);
        canvas_frame(rect, 3);
        canvas_text(speeds[i].name, rect.x + (rect.w - canvas_text_width(speeds[i].name, 4)) / 2,
                    rect.y + 16, 4);
        if (i == speed) {
            canvas_invert(rect);
        }
    }
}

// La journée en une barre, pour voir ce que le cadran cache.
static void draw_day(void)
{
    canvas_frame((epd_rect_t){120, 110, 720, 28}, 3);
    for (int i = 0; i < FIELD_COUNT; i += 2) {
        int width = (fields[i + 1].value - fields[i].value) / 2;
        canvas_fill((epd_rect_t){120 + fields[i].value / 2, 110, width > 0 ? width : 0, 28}, true);
    }
    canvas_text("0", 120, 146, 3);
    canvas_text("12", 464, 146, 3);
    canvas_text("24", 808, 146, 3);
}

static void compose_page(void)
{
    canvas_fill(screen, false);
    canvas_text(titles[control], 12, 10, 3);
    if (control == CONTROL_RINGS) {
        for (int i = 0; i < TRACE_FIELD_COUNT; i++) {
            draw_field(&trace_fields[i], trace_fields[i].value, i == selected);
        }
        rings.center_x = DIAL_X;
        rings.center_y = DIAL_Y;
        draw_dial_face();
        draw_dial_marks(trace_fields[selected].value);
    } else {
        if (control == CONTROL_CURVE) {
            draw_speeds();
        } else if (control == CONTROL_POPUP) {
            draw_day();
        } else {
            canvas_text("TOUCHER UNE HEURE", 12, 432, 3);
            canvas_text("LA REGLER A LA MOLETTE.", 12, 464, 3);
            canvas_text("RETOUCHER POUR FINIR.", 12, 496, 3);
        }
        canvas_text("TIGRE", 200, 232, 4);
        canvas_text("LUCARNE", 500, 437, 4);
        for (int i = 0; i < FIELD_COUNT; i++) {
            draw_field(&fields[i], fields[i].value, false);
            // Invite à tourner.
            if (control == CONTROL_CURVE) {
                canvas_turn_arrow(fields[i].x + 205, fields[i].y + 21, 14);
            }
        }
    }
}

static void draw_page(void)
{
    compose_page();
    show(screen, CLEAN);
    wait_screen();
    dirty = false;
    dirty_dial.w = 0;
}

static epd_rect_t option_rect(int index)
{
    return (epd_rect_t){12, 54 + index * 53, 936, 47};
}

static void draw_option(int index)
{
    char text[24] = "";
    epd_rect_t rect = option_rect(index);
    canvas_fill(rect, false);
    canvas_frame(rect, 2);
    if (index == OPTION_COUNT) {
        canvas_text("REMETTRE LES HEURES A 14:00 ET 16:00", rect.x + 16, rect.y + 13, 3);
        return;
    }
    int value = *options[index].value;
    // 235 pixels par pouce.
    snprintf(text, sizeof(text), "%d %s", options[index].pixels ? (value * 254 + 1175) / 2350 : value,
             options[index].unit);
    canvas_text(options[index].name, rect.x + 16, rect.y + 13, 3);
    canvas_text(text, rect.x + rect.w - 16 - canvas_text_width(text, 3), rect.y + 13, 3);
}

static void draw_settings(void)
{
    canvas_fill(screen, false);
    canvas_text("REGLAGES - TOUCHER POUR CHANGER", 12, 16, 3);
    for (int i = 0; i <= (int)OPTION_COUNT; i++) {
        draw_option(i);
    }
    show(screen, CLEAN);
    wait_screen();
    dirty = false;
    dirty_dial.w = 0;
}

static void reset_times(void)
{
    for (int i = 0; i < FIELD_COUNT; i++) {
        fields[i].value = i % 2 ? FIRST_END : FIRST_START;
    }
    trace_fields[0].value = FIRST_START;
    trace_fields[1].value = FIRST_END;
}

static void touch_settings(const touch_sample_t *sample)
{
    for (int i = 0; i <= (int)OPTION_COUNT; i++) {
        epd_rect_t rect = option_rect(i);
        if (sample->y < rect.y || sample->y >= rect.y + rect.h) {
            continue;
        }
        if (i == (int)OPTION_COUNT) {
            reset_times();
            in_settings = false;
            draw_page();
            return;
        }
        int choice = 0;
        while (choice < 3 && options[i].choices[choice] != *options[i].value) {
            choice++;
        }
        *options[i].value = options[i].choices[(choice + 1) % 4];
        draw_option(i);
        show(rect, FAST);
        wait_screen();
        return;
    }
}

// Gestes ---------------------------------------------------------------------------------

static int find_field(const field_t *list, int count, const touch_sample_t *sample)
{
    int best = -1, best_distance = 0;
    for (int i = 0; i < count; i++) {
        epd_rect_t rect = field_rect(&list[i]);
        int dx = sample->x - (rect.x + rect.w / 2), dy = sample->y - (rect.y + rect.h / 2);
        if (abs(dx) > rect.w / 2 + FIELD_MARGIN || abs(dy) > rect.h / 2 + FIELD_MARGIN) {
            continue;
        }
        int distance = dx * dx + dy * dy;
        if (best < 0 || distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }
    return best;
}

static bool on_dial(const touch_sample_t *sample)
{
    return hypotf(sample->x - rings.center_x, sample->y - rings.center_y) <=
           DIAL_RADIUS + DIAL_MARGIN;
}

static void draw_value(const field_t *field, int value)
{
    if (control == CONTROL_RINGS) {
        mark_value(value);
    }
    draw_readout(field->label, value);
    draw_field(field, value, control != CONTROL_CURVE);
    dirty_rects[0] = readout_rects[control];
    dirty_rects[1] = field_rect(field);
    show(dirty_rects[0], FAST);
    show(dirty_rects[1], FAST);
    dirty = true;
}

static void write_result(const field_t *field, int before, int after, int64_t duration_us)
{
    char from[24], to[24], text[96];
    format_time(from, sizeof(from), before);
    format_time(to, sizeof(to), after);
    snprintf(text, sizeof(text), "%s DE %s A %s EN %.1f S", field->label, from, to,
             duration_us / 1e6);
    printf("GESTURE %d | %s\n", control + 1, text);
    canvas_fill(result_rect, false);
    canvas_text(text, 12, result_rect.y + 2, 3);
}

// Suit le doigt jusqu'au lever. On garde la dernière valeur affichée (SAI-02) : rien n'est
// dessiné après le lever.
static void run_gesture(field_t *field, touch_sample_t sample)
{
    dial_t dial;
    static trace_t trace;
    int before = field->value;
    int64_t start = sample.at_us;
    if (control == CONTROL_RINGS) {
        trace_begin(&trace, &rings, before);
        trace_move(&trace, sample.x, sample.y);
    } else {
        dial_begin(&dial, sample.x, sample.y, before);
    }
    // Le premier dessin montre que le toucher est pris en compte. Sur un cadran, il montre déjà
    // la valeur touchée : un appui bref, plus court qu'un dessin, a donc un effet.
    int shown = control == CONTROL_RINGS ? trace.value : before;
    draw_value(field, shown);
    while (!failed) {
        while (touch_next(&sample, 0) && sample.down) {
            if (control == CONTROL_RINGS) {
                trace_move(&trace, sample.x, sample.y);
            } else {
                dial_move(&dial, &settings, sample.x, sample.y, sample.at_us);
            }
        }
        if (!sample.down) {
            break;
        }
        uint16_t engines;
        int value = control == CONTROL_RINGS ? trace.value : dial.value;
        failed = !epd_active(&engines);
        if (!failed && !engines && value != shown) {
            draw_value(field, value);
            shown = value;
        }
        vTaskDelay(1);
    }
    lifted_us = sample.at_us;
    field->value = shown;
    write_result(field, before, shown, lifted_us - start);
    wait_screen();
}

// Lance le nettoyage sans attendre sa fin.
static void start_cleaning(void)
{
    show(dirty_rects[0], CLEAN);
    show(dirty_rects[1], CLEAN);
    show(result_rect, CLEAN);
    if (dirty_dial.w) {
        show(dirty_dial, CLEAN);
    }
    dirty = false;
    dirty_dial.w = 0;
}

static void clean_screen(void)
{
    start_cleaning();
    wait_screen();
}

// Molette --------------------------------------------------------------------------------

static bool init_wheel(void)
{
    gpio_config_t config = {
        .pin_bit_mask = BIT64(PIN_WHEEL_PREVIOUS) | BIT64(PIN_WHEEL_PRESS) | BIT64(PIN_WHEEL_NEXT),
        .mode = GPIO_MODE_INPUT,
    };
    return gpio_config(&config) == ESP_OK;
}

static int wheel_pin = -1;  // Broche tenue en ce moment, ou -1.

// Rend la broche qui vient d'être appuyée, ou -1.
static int read_wheel(void)
{
    static const int pins[] = {PIN_WHEEL_PREVIOUS, PIN_WHEEL_PRESS, PIN_WHEEL_NEXT};
    static int candidate = -1;
    int pressed = -1;
    for (int i = 0; i < 3; i++) {
        pressed = gpio_get_level(pins[i]) ? pressed : pins[i];
    }
    bool changed = pressed == candidate && pressed != wheel_pin;
    candidate = pressed;
    if (changed) {
        wheel_pin = pressed;
    }
    return changed ? pressed : -1;
}

// Règle une heure à la molette, jusqu'à ce qu'on touche l'écran ou qu'on appuie sur la molette.
// Rend l'heure touchée ensuite, ou -1. Le dessin n'est jamais attendu : aucun cran n'est perdu.
static int run_wheel(int index, int64_t *start)
{
    field_t *field = &fields[index];
    int before = field->value, shown = before, next = -1, repeats = 0;
    int64_t last = *start, repeat_at = 0;
    bool lifted = false, reported = true;
    draw_value(field, shown);
    while (!failed) {
        touch_sample_t sample;
        if (touch_next(&sample, WHEEL_POLL_MS)) {
            if (sample.down && lifted) {
                next = find_field(fields, FIELD_COUNT, &sample);
                next = next == index ? -1 : next;
                *start = sample.at_us;
                break;
            }
            lifted = lifted || !sample.down;
        }
        int pin = read_wheel();
        int64_t now = esp_timer_get_time();
        if (pin == PIN_WHEEL_PRESS) {
            break;
        }
        bool turned = wheel_pin == PIN_WHEEL_PREVIOUS || wheel_pin == PIN_WHEEL_NEXT;
        if (pin >= 0) {
            repeats = 0;
            repeat_at = now + WHEEL_HOLD_MS * 1000;
        }
        if (turned && (pin >= 0 || now >= repeat_at)) {
            if (pin < 0) {
                repeats++;
                repeat_at = now + WHEEL_REPEAT_MS * 1000;
            }
            if (reported && last != *start) {
                // Un nouveau réglage de la même heure, sans l'avoir retouchée.
                before = field->value;
                *start = now;
            }
            field->value = wheel_move(field->value, wheel_pin == PIN_WHEEL_NEXT ? 1 : -1, repeats,
                                      settings.step_minutes);
            last = now;
            reported = false;
        }
        uint16_t engines;
        failed = failed || !epd_active(&engines);
        if (failed || engines) {
            continue;
        }
        if (field->value != shown) {
            shown = field->value;
            draw_value(field, shown);
        } else if (!turned && !reported && now - last > WHEEL_IDLE_MS * 1000) {
            write_result(field, before, shown, last - *start);
            start_cleaning();
            reported = true;
        }
    }
    wait_screen();
    draw_field(field, field->value, false);
    if (field->value != shown) {
        draw_readout(field->label, field->value);
    }
    if (!reported) {
        write_result(field, before, field->value, last - *start);
    }
    dirty_rects[0] = readout_rects[control];
    dirty_rects[1] = field_rect(field);
    clean_screen();
    return next;
}

// Le cadran se centre sur le doigt, autant que le bord de l'écran le permet.
static void open_popup(const field_t *field, const touch_sample_t *sample)
{
    epd_rect_t *readout = &readout_rects[CONTROL_POPUP];
    rings.center_x = clamp(sample->x, DIAL_RADIUS + 1, EPD_WIDTH - DIAL_RADIUS - 2);
    rings.center_y = clamp(sample->y, DIAL_RADIUS + 1, EPD_HEIGHT - DIAL_RADIUS - 2);
    int left = (int)rings.center_x - DIAL_RADIUS;
    int right = (int)rings.center_x + DIAL_RADIUS;
    // À gauche de préférence : la main d'un droitier cache la droite.
    readout->x = (left >= readout->w + 8 ? left - readout->w - 8 : right + 8) & ~3;
    readout->y = clamp(rings.center_y - DIAL_RADIUS + 8, 72, EPD_HEIGHT);
    dirty_dial = (epd_rect_t){left & ~3, rings.center_y - DIAL_RADIUS, 2 * DIAL_RADIUS + 4,
                              2 * DIAL_RADIUS + 1};
    canvas_paste_disc(rings.center_x, rings.center_y);
    draw_dial_marks(field->value);
    draw_readout(field->label, field->value);
    show(dirty_dial, FAST);
    show(*readout, FAST);
}

static void draw_popup_value(const field_t *field, int value)
{
    mark_value(value);
    draw_readout(field->label, value);
    show(readout_rects[CONTROL_POPUP], FAST);
}

// Le premier geste part de l'heure. Le cadran reste ensuite ouvert un moment : on peut le toucher
// comme le cadran fixe, et chaque toucher prolonge ce moment. Toucher ailleurs le ferme : rend
// alors vrai, et `touched` reçoit ce toucher.
static bool run_popup(field_t *field, touch_sample_t *touched)
{
    popup_t popup;
    static trace_t trace;
    touch_sample_t sample = *touched;
    int before = field->value, shown = before, opened_ms = 0;
    int64_t start = sample.at_us;
    bool first = true, outside = false;
    epd_rect_t uncleaned = dirty ? dirty_dial : (epd_rect_t){0};
    popup_begin(&popup, &rings, pause_ms, sample.x, sample.y, before);
    open_popup(field, &sample);
    epd_rect_t covered = epd_union(dirty_dial, readout_rects[CONTROL_POPUP]);
    while (!failed) {
        while (!failed) {
            while (touch_next(&sample, 0) && sample.down) {
                if (first) {
                    popup_move(&popup, sample.x, sample.y, sample.at_us);
                } else {
                    trace_move(&trace, sample.x, sample.y);
                }
            }
            if (!sample.down) {
                break;
            }
            uint16_t engines;
            int value = first ? popup.value : trace.value;
            failed = !epd_active(&engines);
            if (!failed && !engines) {
                opened_ms = opened_ms ? opened_ms : (esp_timer_get_time() - start) / 1000;
                if (value != shown) {
                    shown = value;
                    draw_popup_value(field, shown);
                }
            }
            vTaskDelay(1);
        }
        lifted_us = sample.at_us;
        wait_screen();
        opened_ms = opened_ms ? opened_ms : (esp_timer_get_time() - start) / 1000;
        // On garde la dernière valeur affichée (SAI-02). Seule exception : un trait vif, lâché sur
        // une heure avant tout dessin, choisit cette heure.
        if (first && shown == before) {
            popup_end(&popup);
            if (popup.value != shown) {
                shown = popup.value;
                draw_popup_value(field, shown);
                wait_screen();
            }
        }
        first = false;
        bool again = false;
        while (!failed && !again &&
               esp_timer_get_time() - lifted_us < open_seconds * INT64_C(1000000)) {
            again = touch_next(&sample, WHEEL_POLL_MS) && sample.down;
        }
        outside = again && !on_dial(&sample);
        if (!again || outside) {
            break;
        }
        // Comme sur le cadran fixe, un appui bref a un effet immédiat.
        trace_begin(&trace, &rings, shown);
        trace_move(&trace, sample.x, sample.y);
        if (trace.value != shown) {
            shown = trace.value;
            draw_popup_value(field, shown);
        }
    }
    *touched = sample;
    field->value = shown;
    compose_page();
    write_result(field, before, shown, lifted_us - start);
    char text[32];
    snprintf(text, sizeof(text), "CADRAN EN %d MS", opened_ms);
    printf("%s\n", text);
    canvas_text(text, 640, 10, 3);
    show(screen, FAST);
    wait_screen();
    dirty = true;
    dirty_dial = uncleaned.w ? epd_union(covered, uncleaned) : covered;
    dirty_rects[0].w = 0;
    dirty_rects[1].w = 0;
    return outside;
}

static void touch_page(const touch_sample_t *sample)
{
    if (control != CONTROL_RINGS) {
        int index = find_field(fields, FIELD_COUNT, sample);
        if (control == CONTROL_WHEEL) {
            int64_t start = sample->at_us;
            touch_sample_t rest;
            while (index >= 0) {
                index = run_wheel(index, &start);
            }
            while (touch_next(&rest, 200) && rest.down) {
            }
            return;
        }
        if (control == CONTROL_POPUP) {
            touch_sample_t touched = *sample;
            // Toucher une autre heure ferme le cadran et l'ouvre à cet endroit.
            while (index >= 0 && run_popup(&fields[index], &touched)) {
                index = find_field(fields, FIELD_COUNT, &touched);
            }
            return;
        }
        if (index >= 0) {
            run_gesture(&fields[index], *sample);
            return;
        }
        for (int i = 0; i < SPEED_COUNT; i++) {
            epd_rect_t rect = speed_rect(i);
            if (sample->x >= rect.x && sample->x < rect.x + rect.w && sample->y >= rect.y) {
                speed = i;
                settings.turn_minutes = speeds[i].turn_minutes;
                settings.speed_counts = speeds[i].speed_counts;
                // Chaque vitesse part des mêmes heures, pour comparer.
                reset_times();
                draw_page();
            }
        }
        return;
    }
    int index = find_field(trace_fields, TRACE_FIELD_COUNT, sample);
    if (on_dial(sample)) {
        run_gesture(&trace_fields[selected], *sample);
    } else if (index >= 0 && index != selected) {
        selected = index;
        for (int i = 0; i < TRACE_FIELD_COUNT; i++) {
            draw_field(&trace_fields[i], trace_fields[i].value, i == selected);
            dirty_rects[i] = field_rect(&trace_fields[i]);
            show(dirty_rects[i], FAST);
        }
        mark_value(trace_fields[selected].value);
        dirty = true;
        lifted_us = esp_timer_get_time();
        wait_screen();
    }
}

static void turn_wheel(int pin)
{
    if (pin == PIN_WHEEL_PRESS) {
        in_settings = !in_settings;
    } else if (in_settings) {
        in_settings = false;
    } else {
        control = (control + (pin == PIN_WHEEL_NEXT ? 1 : CONTROL_COUNT - 1)) % CONTROL_COUNT;
        // Chaque contrôle part des mêmes heures, pour comparer.
        reset_times();
    }
    if (in_settings) {
        draw_settings();
    } else {
        draw_page();
    }
}

static void run(void)
{
    // Le cadran qui s'ouvre est prêt d'avance.
    canvas_fill(screen, false);
    rings.center_x = DIAL_X;
    rings.center_y = DIAL_Y;
    draw_dial_face();
    canvas_keep_disc(DIAL_X, DIAL_Y);
    draw_page();
    touch_flush();
    printf("CONTROLS ready\n");
    while (!failed) {
        touch_sample_t sample;
        if (touch_next(&sample, WHEEL_POLL_MS)) {
            if (!sample.down) {
                continue;
            }
            bool was_settings = in_settings;
            if (was_settings) {
                touch_settings(&sample);
            } else {
                touch_page(&sample);
            }
            // Un geste lit déjà le lever du doigt. Sinon, on l'attend.
            while (!dirty && touch_next(&sample, 200) && sample.down) {
            }
            continue;
        }
        int pin = read_wheel();
        if (pin >= 0) {
            turn_wheel(pin);
            touch_flush();
        } else if (dirty && esp_timer_get_time() - lifted_us >
                                (control == CONTROL_RINGS ? DIAL_CLEAN_DELAY_MS : CLEAN_DELAY_MS) * 1000) {
            clean_screen();
        }
    }
    printf("CONTROLS FAILED: the screen controller stopped answering\n");
}

void app_main(void)
{
    printf("time_controls\n");
    if (!epd_init()) {
        printf("EPD FAILED: no answer from the screen controller\n");
        return;
    }
    if (!touch_init() || !init_wheel()) {
        printf("TOUCH FAILED: no answer from the touch controller or the wheel\n");
        return;
    }
    printf("CALIBRATION %s\n", touch_load_calibration() ? "loaded" : "missing");
    do {
        failed = false;
        run();
    } while (epd_init());
    printf("EPD FAILED: no answer after a restart\n");
}
