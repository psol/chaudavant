// SPDX-License-Identifier: MPL-2.0
// Lisibilité mesurée (AFF-10) : des horaires et des noms au hasard. Aucun texte n'en touche un autre, ni un trait, ni le
// bord de l'écran. Chaque outil de dessin est intercepté : le test sait ainsi ce qu'il dessine, et où.
#include <stdio.h>
#include <string.h>

#include "dial.h"
#include "local_time.h"
#include "random_runs.h"
#include "screen.h"
#include "unity.h"

#define GAP 3  // Pixels blancs au moins autour d'un texte.
#define EDGE 2 // Et au moins jusqu'au bord de l'écran.
#define AT_WIDEST (20 * 60 + 40) // « 20:40 »
#define SIZE (SCREEN_WIDTH * SCREEN_HEIGHT)

static uint8_t bits[PAGE_BYTES(SCREEN_WIDTH, SCREEN_HEIGHT)], new_bits[sizeof(bits)];
static page_t page = {SCREEN_WIDTH, SCREEN_HEIGHT, bits}, drawn = {SCREEN_WIDTH, SCREEN_HEIGHT, new_bits};
// Pour chaque pixel : ce qui est noir, et ce qui est trop près d'un texte. Le nombre désigne le texte, 1 pour une forme.
static uint16_t black[SIZE], near_text[SIZE];
static int last_id;
static bool is_clock;      // Les chiffres de l'heure sont un seul texte.
static char problem[160];

void setUp(void)
{
    local_time_set_zone(TIMEZONE_PARIS);
}

void tearDown(void)
{
}

static void report(const char *what, int x, int y)
{
    if (!problem[0]) {
        snprintf(problem, sizeof(problem), "%s, en %d,%d", what, x, y);
    }
}

// Une forme blanche peut cacher un texte, comme le bandeau les noms des jours, mais en entier. Coupé, il reste signalé.
static void cover_texts(const int *list, int count)
{
    static bool cut[1000];
    memset(cut, 0, sizeof(cut));
    for (int i = 0; i < count; i++) {
        black[list[i]] = 0;
    }
    for (int i = 0; i < SIZE; i++) {
        cut[black[i]] = true;
    }
    for (int i = 0; i < count; i++) {
        if (near_text[list[i]] && !cut[near_text[list[i]]]) {
            near_text[list[i]] = 0;
        }
    }
}

// Regarde ce que `drawn` vient de recevoir, puis l'ajoute.
static void add_drawn(const char *text, ink_t ink)
{
    int id = text ? is_clock ? last_id : ++last_id : 1;
    static int list[SIZE];
    int count = 0;
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        const uint8_t *row = new_bits + y * PAGE_BYTES(SCREEN_WIDTH, 1);
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            if (!row[x / 8]) {
                x |= 7;
            } else if (row[x / 8] & (0x80 >> (x % 8))) {
                list[count++] = y * SCREEN_WIDTH + x;
            }
        }
    }
    if (!text && ink == PAINT_WHITE) {
        cover_texts(list, count);
    }
    for (int i = 0; i < count; i++) {
        int at = list[i], x = at % SCREEN_WIDTH, y = at / SCREEN_WIDTH;
        if (near_text[at] && near_text[at] != id) {
            report(text ? text : "une forme touche un texte", x, y);
        }
        if (!text) {
            black[at] = ink == PAINT_BLACK;
            continue;
        }
        if (ink == PAINT_WHITE) { // Les chiffres d'une case choisie : du noir tout autour.
            for (int dy = -GAP; dy <= GAP; dy += GAP) {
                for (int dx = -GAP; dx <= GAP; dx += GAP) {
                    if (!black[(y + dy) * SCREEN_WIDTH + x + dx]) {
                        report(text, x, y);
                    }
                }
            }
            near_text[at] = id;
            continue;
        }
        if (x < EDGE || y < EDGE || x >= SCREEN_WIDTH - EDGE || y >= SCREEN_HEIGHT - EDGE) {
            report(text, x, y);
            continue;
        }
        for (int dy = -GAP; dy <= GAP; dy++) {
            for (int dx = -GAP; dx <= GAP; dx++) {
                int near_x = x + dx, near_y = y + dy, near = near_y * SCREEN_WIDTH + near_x;
                if (near_x < 0 || near_y < 0 || near_x >= SCREEN_WIDTH || near_y >= SCREEN_HEIGHT) {
                    continue;
                }
                if (black[near] && black[near] != id) {
                    report(text, x, y);
                }
                near_text[near] = id;
            }
        }
    }
    for (int i = 0; text && ink == PAINT_BLACK && i < count; i++) {
        black[list[i]] = id;
    }
    memset(new_bits, 0, sizeof(new_bits));
}

#define SHAPE(name, parameters, arguments, ink)            \
    void __real_##name parameters;                         \
    void __wrap_##name parameters;                         \
    void __wrap_##name parameters                          \
    {                                                      \
        __real_##name arguments;                           \
        to = &drawn;                                       \
        __real_##name arguments;                           \
        add_drawn(NULL, ink);                              \
    }

// Une forme blanche se compte comme noire dans `drawn`, puis efface.
void __real_paint_rect(page_t *to, rect_t rect, ink_t ink);
void __wrap_paint_rect(page_t *to, rect_t rect, ink_t ink);
void __wrap_paint_rect(page_t *to, rect_t rect, ink_t ink)
{
    __real_paint_rect(to, rect, ink);
    __real_paint_rect(&drawn, rect, PAINT_BLACK);
    add_drawn(NULL, ink);
}

void __real_paint_rounded(page_t *to, rect_t rect, int radius, ink_t ink);
void __wrap_paint_rounded(page_t *to, rect_t rect, int radius, ink_t ink);
void __wrap_paint_rounded(page_t *to, rect_t rect, int radius, ink_t ink)
{
    __real_paint_rounded(to, rect, radius, ink);
    __real_paint_rounded(&drawn, rect, radius, PAINT_BLACK);
    add_drawn(NULL, ink);
}

void __real_paint_sector(page_t *to, point_t center, sector_t sector, ink_t ink);
void __wrap_paint_sector(page_t *to, point_t center, sector_t sector, ink_t ink);
void __wrap_paint_sector(page_t *to, point_t center, sector_t sector, ink_t ink)
{
    __real_paint_sector(to, center, sector, ink);
    __real_paint_sector(&drawn, center, sector, PAINT_BLACK);
    add_drawn(NULL, ink);
}

SHAPE(paint_box, (page_t *to, rect_t rect, int radius, int thickness), (to, rect, radius, thickness), PAINT_BLACK)
SHAPE(paint_ring, (page_t *to, point_t center, float radius, float thickness), (to, center, radius, thickness),
      PAINT_BLACK)

void __real_paint_image(page_t *to, const uint8_t *image, int width, int height, int x, int y);
void __wrap_paint_image(page_t *to, const uint8_t *image, int width, int height, int x, int y);
void __wrap_paint_image(page_t *to, const uint8_t *image, int width, int height, int x, int y)
{
    __real_paint_image(to, image, width, height, x, y);
    __real_paint_image(&drawn, image, width, height, x, y);
    add_drawn("le logo", PAINT_BLACK);
}

void __real_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink);
void __wrap_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink);
void __wrap_paint_text(page_t *to, const font_t *font, const char *text, int x, int y, align_t align, ink_t ink)
{
    __real_paint_text(to, font, text, x, y, align, ink);
    __real_paint_text(&drawn, font, text, x, y, align, ink);
    is_clock = font > &font_clock[0] && font < &font_clock[CLOCK_FONTS];
    add_drawn(text, ink);
    is_clock = false;
}

void __real_paint_text_arc(page_t *to, const font_t *font, const char *text, arc_line_t line, align_t align, ink_t ink);
void __wrap_paint_text_arc(page_t *to, const font_t *font, const char *text, arc_line_t line, align_t align, ink_t ink);
void __wrap_paint_text_arc(page_t *to, const font_t *font, const char *text, arc_line_t line, align_t align, ink_t ink)
{
    __real_paint_text_arc(to, font, text, line, align, ink);
    __real_paint_text_arc(&drawn, font, text, line, align, ink);
    add_drawn(text, ink);
}

void __real_paint_clear(page_t *to);
void __wrap_paint_clear(page_t *to);
void __wrap_paint_clear(page_t *to)
{
    __real_paint_clear(to);
    memset(new_bits, 0, sizeof(new_bits));
    memset(black, 0, sizeof(black));
    memset(near_text, 0, sizeof(near_text));
    last_id = 1;
    problem[0] = 0;
}

static targets_t targets;

static void draw(view_t *view)
{
    slot_order(&view->program, view->order);
    screen_draw(view, &page, &targets);
}

static view_t random_view(random_t *random, int count, const char *const *names, int name_count)
{
    view_t view = {.unlocked = random_chance(random, 80), .minute = random_between(random, 0, DAY_END - 1),
                   .shown_day = random_between(random, 0, DAY_COUNT - 1), .charge = random_between(random, 0, 100)};
    view.center = view.unlocked ? CENTER_HOUR : CENTER_LOGO;
    view.slots_react = view.unlocked;
    if (view.unlocked && random_chance(random, 60)) {
        static const center_text_t TEXTS[] = {CENTER_TEXT_MODIFIED, CENTER_TEXT_SYNCING, CENTER_TEXT_SAVED,
                                              CENTER_TEXT_ANSWERS, CENTER_TEXT_PLUG_ON, CENTER_TEXT_PLUG_OFF};
        view.center = (center_t)random_between(random, CENTER_PLUG_WAITING, CENTER_PLUG_CHECKED);
        view.center_text = TEXTS[random_between(random, 0, 5)];
        view.band = random_chance(random, 50) ? BAND_NONE : random_chance(random, 50) ? BAND_TURNS_ON : BAND_TURNS_OFF;
        view.band_button = view.band ? BUTTON_UNDO : BUTTON_NONE;
    }
    view.program.today = 20831 + random_between(random, 0, 6);
    // Le nombre de noms est premier : ce pas ne donne jamais deux fois le même.
    int first = random_between(random, 0, name_count - 1), step = random_between(random, 1, name_count - 1);
    for (int i = 0; i < count; i++) {
        int start = random_between(random, 0, (DAY_END - SLOT_MIN) / SLOT_STEP) * SLOT_STEP;
        int length = random_between(random, SLOT_MIN / SLOT_STEP, random_chance(random, 50) ? 12 : 100) * SLOT_STEP;
        int end = start + length > DAY_END ? DAY_END : start + length;
        slot_add(&view.program, names[(first + i * step) % name_count], (span_t){start, end});
        for (int day = 0; day < DAY_COUNT; day++) {
            slot_set_active(&view.program, i, day, random_chance(random, 70));
        }
    }
    return view;
}

// Ce que peut dire la feuille, quelle que soit l'action : un nom parmi les plus larges, et chaque ligne de la prise.
static void open_sheet(random_t *random, view_t *view)
{
    view->control = CONTROL_SHEET;
    change_t *changes[] = {&view->undo, &view->redo};
    for (int i = 0; i < 2; i++) {
        *changes[i] = (change_t){.kind = random_between(random, CHANGE_NONE, CHANGE_SPAN),
                                 .slot = random_between(random, 0, view->program.count - 1),
                                 .day = random_between(random, 0, DAY_COUNT - 1),
                                 .active = random_chance(random, 50),
                                 .after = {AT_WIDEST, AT_WIDEST}};
    }
    view->can_undo = random_chance(random, 50);
    view->can_redo = random_chance(random, 50);
    view->plug_line = random_between(random, PLUG_LINE_SYNCING, PLUG_LINE_OFF);
    bool unreachable = view->plug_line == PLUG_LINE_UNREACHABLE;
    view->plug_button = unreachable ? BUTTON_RETRY : view->plug_line >= PLUG_LINE_ON ? BUTTON_TURN_BACK_ON : BUTTON_NONE;
    view->since = utc_from_local(view->program.today - random_between(random, 0, 1) * random_between(random, 0, 400),
                                 random_between(random, 0, DAY_END - 1) * 60);
}

static void check_random_screen(random_t *random)
{
    static const char *const NAMES[] = {"Tigre", "Glacier", "Objectif", "Long", "Musique", "Balai", "Été", "Matin tôt",
                                        "Après-midi", "Télétravail", "Maman dort"};
    view_t view = random_view(random, random_between(random, 2, SLOT_MAX), NAMES, 11);
    if (view.unlocked && random_chance(random, 30)) {
        open_sheet(random, &view);
    }
    draw(&view);
    char message[400];
    int length = snprintf(message, sizeof(message), "%s :", problem);
    for (int i = 0; i < view.program.count; i++) {
        const slot_t *slot = &view.program.slots[i];
        length += snprintf(message + length, sizeof(message) - length, " %s %d-%d", slot->name, slot->span.start,
                           slot->span.end);
    }
    TEST_ASSERT_TRUE_MESSAGE(!problem[0], message);
}

static void test_AFF_10_no_text_touches_anything(void)
{
    random_runs(300, check_random_screen);
}

// La place la plus serrée : le jour le plus long au-dessus d'une plage qui finit à minuit, feuille ouverte.
static void test_AFF_16_3_the_title_is_clear_of_the_ring(void)
{
    for (int end = 20 * 60; end <= DAY_END; end += SLOT_STEP) {
        for (int active = 0; active < 2; active++) {
            view_t view = {.unlocked = true, .center = CENTER_HOUR, .control = CONTROL_SHEET};
            slot_add(&view.program, "Tigre", (span_t){19 * 60, end});
            slot_set_active(&view.program, 0, 0, active);
            draw(&view);
            TEST_ASSERT_TRUE_MESSAGE(!problem[0], problem);
        }
    }
}

// Le plus large de chaque ligne, avec les noms les plus larges que l'on accepte.
static void test_AFF_16_the_rows_are_clear_of_their_buttons(void)
{
    static const char *const NAMES[] = {"Réveil tardif", "Moustache", "Après-midi", "&&&&&&&&&", "Télétravail", "Maman dort"};
    for (int i = 0; i < 6; i++) {
        TEST_ASSERT_TRUE(screen_name_fits(NAMES[i]));
        for (int kind = CHANGE_ACTIVE; kind <= CHANGE_SPAN; kind++) {
            view_t view = {.unlocked = true, .center = CENTER_HOUR, .control = CONTROL_SHEET, .can_undo = true, .can_redo = true,
                           .plug_line = PLUG_LINE_UNREACHABLE, .plug_button = BUTTON_RETRY};
            view.program.today = 20831;
            view.since = utc_from_local(view.program.today - (kind == CHANGE_SPAN ? 388 : 0), AT_WIDEST * 60);
            slot_add(&view.program, NAMES[i], (span_t){19 * 60, 20 * 60});
            view.undo = view.redo = (change_t){.kind = kind, .active = true, .after = {AT_WIDEST, AT_WIDEST}};
            draw(&view);
            TEST_ASSERT_TRUE_MESSAGE(!problem[0], problem);
        }
    }
}

// Le cadran, avec les noms les plus larges que l'on accepte : chaque heure avec 5 minutes de plus que la précédente.
static void test_SAI_10_the_dial_is_legible(void)
{
    static const char *const NAMES[] = {"Réveil tardif", "Moustache", "Après-midi", "&&&&&&&&&", "Télétravail", "Maman dort"};
    for (int hour = 0; hour < 24; hour++) {
        slot_t slot = {0};
        strcpy(slot.name, NAMES[hour % 6]);
        TEST_ASSERT_TRUE(screen_name_fits(slot.name));
        int minute = hour * 60 + hour % 12 * SLOT_STEP;
        finger_t finger = {hour % 2 ? 0 : SCREEN_WIDTH - 1, hour < 12 ? 0 : SCREEN_HEIGHT - 1, 0};
        dial_t dial;
        paint_clear(&page);
        dial_open(&dial, &slot, hour % 2, minute, finger);
        dial_draw(&dial, &page, minute);
        char message[240];
        snprintf(message, sizeof(message), "%s : %s %d:%02d", problem, slot.name, minute / 60, minute % 60);
        TEST_ASSERT_TRUE_MESSAGE(!problem[0], message);
    }
}

// Les blancs annoncés dans screen_design.md, avec une plage du matin de chaque côté du texte.
static void test_AFF_17_the_center_is_clear_of_the_morning(void)
{
    const struct {
        center_text_t text;
        int gap;
    } CASES[] = {{CENTER_TEXT_MODIFIED, 24}, {CENTER_TEXT_SYNCING, 20}, {CENTER_TEXT_SAVED, 24},
                 {CENTER_TEXT_ANSWERS, 24},  {CENTER_TEXT_PLUG_ON, 24}, {CENTER_TEXT_PLUG_OFF, 24}};
    for (int i = 0; i < 6; i++) {
        view_t view = {.unlocked = true, .center = CENTER_PLUG_WAITING, .center_text = CASES[i].text};
        slot_add(&view.program, "Tigre", (span_t){240, 480});
        slot_set_active(&view.program, 0, 0, true);
        draw(&view);
        // Le bord des plages du matin est à 152 du centre (270, 440).
        int farthest = 0;
        for (int y = 340; y < 530; y++) {
            for (int x = 130; x < 410; x++) {
                int square = (x - 270) * (x - 270) + (y - 440) * (y - 440);
                if (square < 148 * 148 && square > farthest && paint_is_black(&page, x, y)) {
                    farthest = square;
                }
            }
        }
        int room = 152 - CASES[i].gap;
        TEST_ASSERT_GREATER_THAN_INT(0, farthest);
        TEST_ASSERT_LESS_OR_EQUAL_INT_MESSAGE(room * room, farthest, "Le texte est trop près d'une plage");
    }
}

// La mesure elle-même : un nom trop long se voit.
static void test_a_name_too_long_is_seen(void)
{
    view_t view = {.center = CENTER_HOUR, .unlocked = true};
    for (int i = 0; i < SLOT_MAX; i++) {
        char name[SLOT_NAME_SIZE];
        snprintf(name, sizeof(name), "Petit déjeuner %d", i + 1);
        slot_add(&view.program, name, (span_t){480 + i * 60, 540 + i * 60});
        slot_set_active(&view.program, i, 0, true);
    }
    draw(&view);
    TEST_ASSERT_TRUE(problem[0]);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_AFF_10_no_text_touches_anything);
    RUN_TEST(test_AFF_16_3_the_title_is_clear_of_the_ring);
    RUN_TEST(test_AFF_16_the_rows_are_clear_of_their_buttons);
    RUN_TEST(test_SAI_10_the_dial_is_legible);
    RUN_TEST(test_AFF_17_the_center_is_clear_of_the_morning);
    RUN_TEST(test_a_name_too_long_is_seen);
    return UNITY_END();
}
