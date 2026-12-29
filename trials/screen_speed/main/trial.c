// SPDX-License-Identifier: MPL-2.0
#include "trial.h"

#include <stdio.h>
#include <stdlib.h>

#include "bench.h"
#include "epd.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "text.h"
#include "touch.h"

// Réglages.
#define MARKER_SIZE 160  // Un cadre plus large que le doigt, pour le voir tout autour.
#define MARKER_BORDER 20
#define CELL_SIZE 48
#define CROSS_SIZE 48
#define CROSS_LINE 4
#define TRACE_STEPS 40
#define TRACE_CELLS 4
#define MAX_JOBS 16     // Un par bit du registre des moteurs.
#define MAX_ERASURES 32
#define ENGINE_TIMEOUT_US 20000
#define CLEAN_DELAY_MS 300  // Doigt levé depuis ce temps : on efface les traces.

// Disposition de l'écran.
#define HEADER_HEIGHT 56
#define AREA_TOP 64
#define AREA_BOTTOM 448
#define BUTTON_TOP 460
#define BUTTON_WIDTH 80
#define ROW_TOP 68
#define ROW_HEIGHT 76
#define ROW_LEFT 160

typedef enum {
    BUTTON_FOLLOW = 5,  // Les cinq premiers boutons choisissent le mode.
    BUTTON_CLEAN,
    BUTTON_TRACES,
    BUTTON_GREYS,
    BUTTON_CLEAR,
    BUTTON_BENCH,
    BUTTON_CALIBRATE,
    BUTTON_COUNT,
} button_t;

static const struct {
    epd_mode_t mode;
    const char *name;
} modes[] = {
    {EPD_MODE_DU, "DU"},     {EPD_MODE_6, "MODE 6"},   {EPD_MODE_7, "MODE 7"},
    {EPD_MODE_GL16, "GL16"}, {EPD_MODE_GC16, "GC16"},
};
#define MODE_COUNT 5

typedef struct {
    epd_rect_t rect;
    uint16_t engines;
    int64_t sampled_us;  // Lecture du toucher affichée par ce dessin, ou 0.
} job_t;

typedef struct {
    int count;
    int64_t first_us, last_us, max_us, delay_sum_us, delay_max_us;
} image_stat_t;

typedef struct {
    int count;
    int64_t last_us, min_us, max_us, sum_us;
} touch_stat_t;

static int mode_index = 1;  // Mode 6, le plus prometteur au premier essai.

// Que faire quand un dessin est encore en cours ?
static enum {
    FOLLOW_WAIT,      // Attendre sa fin.
    FOLLOW_ELSEWHERE, // Dessiner tout de suite, sauf au même endroit.
    FOLLOW_FORCE,     // Dessiner tout de suite, même au même endroit.
    FOLLOW_COUNT,
} follow;
static const char *const follow_names[] = {"ATTEND", "CUMULE", "FORCE"};

// Dessin qui efface les traces après le geste.
static enum { CLEAN_GC16, CLEAN_GL16, CLEAN_NONE, CLEAN_COUNT } clean;
static const char *const clean_names[] = {"NET GC", "NET GL", "NET 0"};
static bool failed;

static job_t jobs[MAX_JOBS];
static int job_count;
static epd_rect_t erasures[MAX_ERASURES];
static int erasure_count;
static epd_rect_t marker = {-MARKER_SIZE, 0, MARKER_SIZE, MARKER_SIZE};
static image_stat_t images;
static epd_rect_t dirty;  // Zone dessinée depuis le dernier nettoyage. Vide si w vaut 0.
static int64_t lifted_us;
static char report[64];

// Contenu de l'écran ---------------------------------------------------------------------

typedef struct {
    const char *text;
    int x, y, scale;
    bool inverted;
} label_t;

static uint8_t shade_label(int x, int y, const void *context)
{
    const label_t *label = context;
    bool ink = text_ink(label->text, label->scale, x - label->x, y - label->y);
    return ink != label->inverted ? EPD_BLACK : EPD_WHITE;
}

static uint8_t shade_marker(int x, int y, const void *context)
{
    const epd_rect_t *at = context;
    int left = x - at->x, top = y - at->y;
    bool inside = left >= 0 && left < at->w && top >= 0 && top < at->h;
    bool hole = left >= MARKER_BORDER && left < at->w - MARKER_BORDER && top >= MARKER_BORDER &&
                top < at->h - MARKER_BORDER;
    return inside && !hole ? EPD_BLACK : EPD_WHITE;
}

// context : le centre de la croix.
static uint8_t shade_cross(int x, int y, const void *context)
{
    const int *center = context;
    return abs(x - center[0]) < CROSS_LINE || abs(y - center[1]) < CROSS_LINE ? EPD_BLACK
                                                                              : EPD_WHITE;
}

static uint8_t shade_square(int x, int y, const void *context)
{
    const epd_rect_t *at = context;
    bool inside = x >= at->x && x < at->x + at->w && y >= at->y && y < at->y + at->h;
    return inside ? EPD_BLACK : EPD_WHITE;
}

static uint8_t shade_greys(int x, int y, const void *context)
{
    return (x - ROW_LEFT) / CELL_SIZE;
}

// Dessine et attend la fin.
static void draw(epd_rect_t rect, epd_shader_t shader, const void *context, epd_mode_t mode)
{
    failed = failed || !epd_load(rect, shader, context) || !epd_start(rect, mode) ||
             !epd_wait_idle();
}

static void draw_header(const char *text)
{
    label_t label = {text, 12, 16, 3, false};
    draw((epd_rect_t){0, 0, EPD_WIDTH, HEADER_HEIGHT}, shade_label, &label, EPD_MODE_DU);
}

static void draw_button(int index)
{
    static const char *const actions[] = {"TRACES", "GRIS", "VIDER", "MESURE", "CALER"};
    label_t label = {.scale = 2};
    label.text = index < MODE_COUNT       ? modes[index].name
                 : index == BUTTON_FOLLOW ? follow_names[follow]
                 : index == BUTTON_CLEAN  ? clean_names[clean]
                                          : actions[index - BUTTON_TRACES];
    label.inverted = index == mode_index;
    label.x = index * BUTTON_WIDTH + 4;
    label.y = BUTTON_TOP + 32;
    epd_rect_t rect = {index * BUTTON_WIDTH, BUTTON_TOP, BUTTON_WIDTH - 4,
                       EPD_HEIGHT - BUTTON_TOP};
    draw(rect, shade_label, &label, EPD_MODE_DU);
}

static void draw_screen(const char *header)
{
    epd_rect_t screen = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    failed = failed || !epd_fill(screen, EPD_WHITE) || !epd_start(screen, EPD_MODE_INIT) ||
             !epd_wait_idle();
    marker.x = -MARKER_SIZE;
    dirty.w = 0;
    draw_header(header);
    for (int i = 0; i < BUTTON_COUNT; i++) {
        draw_button(i);
    }
}

// Suivi du doigt -------------------------------------------------------------------------

static void finish_job(const job_t *job)
{
    int64_t now = esp_timer_get_time();
    if (!job->sampled_us) {
        return;
    }
    if (images.count == 0) {
        images.first_us = now;
    } else if (now - images.last_us > images.max_us) {
        images.max_us = now - images.last_us;
    }
    images.last_us = now;
    images.count++;
    int64_t delay = now - job->sampled_us;
    images.delay_sum_us += delay;
    images.delay_max_us = delay > images.delay_max_us ? delay : images.delay_max_us;
}

static void refresh_jobs(void)
{
    uint16_t engines;
    if (job_count == 0) {
        return;
    }
    if (!epd_active(&engines)) {
        failed = true;
        return;
    }
    int kept = 0;
    for (int i = 0; i < job_count; i++) {
        if (jobs[i].engines & engines) {
            jobs[kept++] = jobs[i];
        } else {
            finish_job(&jobs[i]);
        }
    }
    job_count = kept;
}

// Lance un dessin si aucun autre n'est en cours au même endroit.
static bool launch(epd_rect_t rect, const epd_rect_t *shown, int64_t sampled_us)
{
    uint16_t before, after;
    if (job_count == MAX_JOBS) {
        return false;
    }
    for (int i = 0; i < job_count; i++) {
        if (follow != FOLLOW_FORCE && epd_overlap(rect, jobs[i].rect)) {
            return false;
        }
    }
    if (!epd_load(rect, shade_marker, shown) || !epd_active(&before) ||
        !epd_start(rect, modes[mode_index].mode)) {
        failed = true;
        return false;
    }
    int64_t start = esp_timer_get_time();
    do {
        if (!epd_active(&after)) {
            failed = true;
            return false;
        }
    } while (!(after & ~before) && esp_timer_get_time() - start < ENGINE_TIMEOUT_US);
    // Sans nouveau bit, un moteur a pu être réutilisé : on attend alors tous les moteurs actifs.
    uint16_t added = after & ~before;
    dirty = dirty.w ? epd_union(dirty, rect) : rect;
    jobs[job_count++] = (job_t){rect, added ? added : after, sampled_us};
    return true;
}

static epd_rect_t marker_at(const touch_sample_t *sample)
{
    int x = sample->x - MARKER_SIZE / 2;
    int y = sample->y - MARKER_SIZE / 2;
    x = x < 0 ? 0 : x > EPD_WIDTH - MARKER_SIZE ? EPD_WIDTH - MARKER_SIZE : x;
    y = y < AREA_TOP ? AREA_TOP : y > AREA_BOTTOM - MARKER_SIZE ? AREA_BOTTOM - MARKER_SIZE : y;
    return (epd_rect_t){x & ~3, y, MARKER_SIZE, MARKER_SIZE};
}

static void move_marker(epd_rect_t target, int64_t sampled_us)
{
    bool visible = marker.x >= 0;
    if (target.x == marker.x && target.y == marker.y) {
        return;
    }
    if (follow == FOLLOW_WAIT && job_count > 0) {
        return;
    }
    if (!visible || (follow != FOLLOW_WAIT && !epd_overlap(target, marker))) {
        // Le nouveau repère d'abord. L'ancien s'effacera dans un dessin séparé.
        if (erasure_count < MAX_ERASURES && launch(target, &target, sampled_us)) {
            if (visible) {
                erasures[erasure_count++] = marker;
            }
            marker = target;
        }
    } else if (launch(epd_union(target, marker), &target, sampled_us)) {
        marker = target;
    }
}

static void erase_old_markers(void)
{
    int kept = 0;
    for (int i = 0; i < erasure_count; i++) {
        if (failed || !launch(erasures[i], &marker, 0)) {
            erasures[kept++] = erasures[i];
        }
    }
    erasure_count = kept;
}

static void add_touch(touch_stat_t *stat, int64_t at_us)
{
    if (stat->count++ > 0) {
        int64_t interval = at_us - stat->last_us;
        stat->min_us = stat->count == 2 || interval < stat->min_us ? interval : stat->min_us;
        stat->max_us = interval > stat->max_us ? interval : stat->max_us;
        stat->sum_us += interval;
    }
    stat->last_us = at_us;
}

static void report_drag(const touch_stat_t *touches)
{
    double touch_mean = touches->count > 1 ? touches->sum_us / 1000.0 / (touches->count - 1) : 0;
    double image_mean =
        images.count > 1 ? (images.last_us - images.first_us) / 1000.0 / (images.count - 1) : 0;
    double delay_mean = images.count ? images.delay_sum_us / 1000.0 / images.count : 0;
    printf("DRAG %s %s | touch %d, every %.1f/%.1f/%.1f ms | images %d, every %.0f ms, "
           "worst %.0f | touch to end of refresh %.0f ms, worst %.0f\n",
           modes[mode_index].name, follow_names[follow], touches->count, touches->min_us / 1000.0, touch_mean,
           touches->max_us / 1000.0, images.count, image_mean, images.max_us / 1000.0, delay_mean,
           images.delay_max_us / 1000.0);
    snprintf(report, sizeof(report), "%s %s %d IM %.1f/S RETARD %.0f DOIGT %.0f MS",
             modes[mode_index].name, follow_names[follow], images.count,
             image_mean ? 1000 / image_mean : 0, delay_mean, touch_mean);
}

// Redessine la zone parcourue dans un mode lent, qui efface les traces. Le texte vient après,
// pour ne pas retarder le nettoyage.
static void clean_area(void)
{
    if (clean != CLEAN_NONE) {
        int64_t start = esp_timer_get_time();
        draw(dirty, shade_marker, &marker, clean == CLEAN_GC16 ? EPD_MODE_GC16 : EPD_MODE_GL16);
        printf("CLEAN %s %dx%d, started %.0f ms after the finger left, took %.0f ms\n",
               clean_names[clean], dirty.w, dirty.h, (start - lifted_us) / 1000.0,
               (esp_timer_get_time() - start) / 1000.0);
    }
    dirty.w = 0;
    draw_header(report);
}

static int ms_before_cleaning(void)
{
    int elapsed = (esp_timer_get_time() - lifted_us) / 1000;
    return elapsed < CLEAN_DELAY_MS ? CLEAN_DELAY_MS - elapsed : 0;
}

static void follow_finger(touch_sample_t sample)
{
    touch_stat_t touches = {0};
    touch_sample_t latest = sample;
    bool down = true;
    images = (image_stat_t){0};
    add_touch(&touches, sample.at_us);
    // Après le lever du doigt, on finit les dessins déjà décidés.
    while (!failed) {
        while (down && touch_next(&sample, 0)) {
            down = sample.down;
            lifted_us = sample.at_us;
            if (down) {
                latest = sample;
                add_touch(&touches, sample.at_us);
            }
        }
        refresh_jobs();
        epd_rect_t target = marker_at(&latest);
        move_marker(target, latest.at_us);
        erase_old_markers();
        if (!down && job_count == 0 && erasure_count == 0 && target.x == marker.x &&
            target.y == marker.y) {
            break;
        }
        vTaskDelay(1);
    }
    if (!failed) {
        report_drag(&touches);
    }
}

// Comparaison des modes ------------------------------------------------------------------

static void draw_row_label(int row)
{
    label_t label = {modes[row].name, 12, ROW_TOP + row * ROW_HEIGHT + 14, 3, false};
    draw((epd_rect_t){0, ROW_TOP + row * ROW_HEIGHT, ROW_LEFT - 8, CELL_SIZE}, shade_label,
         &label, EPD_MODE_DU);
}

// Un repère va et vient autant de fois dans chaque mode, puis s'efface : il ne reste que
// les traces.
static void show_traces(void)
{
    draw_screen("TRACES EN COURS");
    for (int row = 0; row < MODE_COUNT && !failed; row++) {
        epd_rect_t at = {ROW_LEFT, ROW_TOP + row * ROW_HEIGHT, CELL_SIZE, CELL_SIZE};
        epd_rect_t nowhere = {-CELL_SIZE, 0, CELL_SIZE, CELL_SIZE};
        draw_row_label(row);
        draw(at, shade_square, &at, modes[row].mode);
        for (int step = 1; step < TRACE_STEPS; step++) {
            int cycle = step % (2 * (TRACE_CELLS - 1));
            int cell = cycle < TRACE_CELLS ? cycle : 2 * (TRACE_CELLS - 1) - cycle;
            epd_rect_t next = at;
            next.x = ROW_LEFT + cell * 2 * CELL_SIZE;
            draw(epd_union(at, next), shade_square, &next, modes[row].mode);
            at = next;
        }
        draw(at, shade_square, &nowhere, modes[row].mode);
    }
    char text[48];
    snprintf(text, sizeof(text), "TRACES APRES %d DESSINS PAR MODE", TRACE_STEPS);
    draw_header(text);
}

static void show_greys(void)
{
    draw_screen("16 GRIS DEMANDES A CHAQUE MODE");
    for (int row = 0; row < MODE_COUNT && !failed; row++) {
        draw_row_label(row);
        draw((epd_rect_t){ROW_LEFT, ROW_TOP + row * ROW_HEIGHT, 16 * CELL_SIZE, CELL_SIZE},
             shade_greys, NULL, modes[row].mode);
    }
}

// Boutons --------------------------------------------------------------------------------

// Moyenne des points lus pendant un appui.
static void read_tap(float *x, float *y)
{
    touch_sample_t sample;
    int count = 0;
    *x = *y = 0;
    touch_flush();
    while (!touch_next(&sample, 1000) || !sample.down) {
    }
    do {
        *x += sample.x;
        *y += sample.y;
        count++;
    } while (touch_next(&sample, 200) && sample.down);
    *x /= count;
    *y /= count;
}

static void calibrate(void)
{
    // Dans l'ordre : haut gauche, haut droite, bas droite, bas gauche.
    static const int centers[4][2] = {{120, 120}, {840, 120}, {840, 420}, {120, 420}};
    float x[4], y[4];
    bool valid = false;
    epd_rect_t screen = {0, 0, EPD_WIDTH, EPD_HEIGHT};
    const char *header = "TOUCHEZ LE CENTRE DE CHAQUE CROIX";
    touch_calibrate(NULL);
    while (!valid && !failed) {
        failed = !epd_fill(screen, EPD_WHITE) || !epd_start(screen, EPD_MODE_INIT) ||
                 !epd_wait_idle();
        draw_header(header);
        for (int i = 0; i < 4 && !failed; i++) {
            epd_rect_t rect = {centers[i][0] - CROSS_SIZE / 2, centers[i][1] - CROSS_SIZE / 2,
                               CROSS_SIZE, CROSS_SIZE};
            draw(rect, shade_cross, centers[i], EPD_MODE_DU);
            read_tap(&x[i], &y[i]);
            printf("CALIBRATION target %d,%d read %.1f,%.1f\n", centers[i][0], centers[i][1],
                   x[i], y[i]);
            failed = failed || !epd_fill(rect, EPD_WHITE) || !epd_start(rect, EPD_MODE_DU) ||
                     !epd_wait_idle();
        }
        float left = (x[0] + x[3]) / 2, right = (x[1] + x[2]) / 2;
        float top = (y[0] + y[1]) / 2, bottom = (y[2] + y[3]) / 2;
        touch_calibration_t result;
        result.x_scale = (centers[1][0] - centers[0][0]) / (right - left);
        result.y_scale = (centers[2][1] - centers[1][1]) / (bottom - top);
        result.x_offset = centers[0][0] - result.x_scale * left;
        result.y_offset = centers[0][1] - result.y_scale * top;
        // Hors de cette plage, un appui a manqué sa croix.
        valid = result.x_scale > 0.8f && result.x_scale < 1.25f && result.y_scale > 0.8f &&
                result.y_scale < 1.25f;
        header = "A REFAIRE - TOUCHEZ CHAQUE CROIX";
        if (valid) {
            touch_calibrate(&result);
            printf("CALIBRATION x = %.3f x + %.1f, y = %.3f y + %.1f, saved: %s\n",
                   result.x_scale, result.x_offset, result.y_scale, result.y_offset,
                   touch_save_calibration() ? "yes" : "no");
        }
    }
    draw_screen("GLISSEZ LE DOIGT");
}

static void press(int index)
{
    if (index < MODE_COUNT) {
        int previous = mode_index;
        mode_index = index;
        draw_button(previous);
        draw_button(index);
    } else if (index == BUTTON_FOLLOW) {
        follow = (follow + 1) % FOLLOW_COUNT;
        draw_button(index);
    } else if (index == BUTTON_CLEAN) {
        clean = (clean + 1) % CLEAN_COUNT;
        draw_button(index);
    } else if (index == BUTTON_TRACES) {
        show_traces();
    } else if (index == BUTTON_GREYS) {
        show_greys();
    } else if (index == BUTTON_CLEAR) {
        draw_screen("GLISSEZ LE DOIGT");
    } else if (index == BUTTON_CALIBRATE) {
        calibrate();
    } else {
        draw_header("MESURES EN COURS");
        failed = failed || !bench_run();
        if (!failed) {
            draw_screen("MESURES FINIES");
        }
    }
}

void trial_run(void)
{
    failed = false;
    job_count = 0;
    erasure_count = 0;
    if (touch_load_calibration()) {
        draw_screen("GLISSEZ LE DOIGT");
    } else {
        calibrate();
    }
    touch_flush();
    printf("TRIAL ready\n");
    while (!failed) {
        touch_sample_t sample;
        if (!touch_next(&sample, dirty.w ? ms_before_cleaning() : 1000)) {
            if (dirty.w) {
                clean_area();
            }
            continue;
        }
        if (!sample.down) {
            continue;
        }
        if (sample.y >= AREA_TOP && sample.y < BUTTON_TOP) {
            follow_finger(sample);
        } else if (sample.y >= BUTTON_TOP && sample.x < BUTTON_COUNT * BUTTON_WIDTH) {
            press(sample.x / BUTTON_WIDTH);
            // Un appui n'agit qu'une fois : on attend que le doigt se lève.
            while (touch_next(&sample, 200) && sample.down) {
            }
        }
        touch_flush();
    }
    printf("TRIAL FAILED: the screen controller stopped answering\n");
}
