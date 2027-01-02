// SPDX-License-Identifier: MPL-2.0
// Les outils de dessin : des formes et des textes dont on connaît la place et la surface.
#include <math.h>
#include <string.h>

#include "page_changes.h"
#include "paint.h"
#include "random_runs.h"
#include "unity.h"

#define WIDTH 300
#define HEIGHT 200
#define GUARD 16 // Octets témoins autour de la page.
#define PI ((float)M_PI)

static uint8_t memory[PAGE_BYTES(WIDTH, HEIGHT) + 2 * GUARD], other_bits[PAGE_BYTES(WIDTH, HEIGHT)];
static page_t page = {WIDTH, HEIGHT, memory + GUARD}, other = {WIDTH, HEIGHT, other_bits};
static const point_t CENTER = {150, 100};

void setUp(void)
{
    memset(memory, 0xa5, sizeof(memory));
    paint_clear(&page);
    paint_clear(&other);
}

void tearDown(void)
{
    for (int i = 0; i < GUARD; i++) {
        TEST_ASSERT_EQUAL_HEX8(0xa5, memory[i]);
        TEST_ASSERT_EQUAL_HEX8(0xa5, memory[sizeof(memory) - 1 - i]);
    }
}

typedef struct {
    int count, left, top, right, bottom;
} black_t;

static black_t black(const page_t *from)
{
    black_t found = {0, WIDTH, HEIGHT, -1, -1};
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            if (paint_is_black(from, x, y)) {
                found.count++;
                found.left = x < found.left ? x : found.left;
                found.right = x > found.right ? x : found.right;
                found.top = y < found.top ? y : found.top;
                found.bottom = y > found.bottom ? y : found.bottom;
            }
        }
    }
    return found;
}

static int count_differences(void)
{
    int count = 0;
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            count += paint_is_black(&page, x, y) != paint_is_black(&other, x, y);
        }
    }
    return count;
}

static void test_rect_covers_its_pixels_and_is_cut_at_the_edges(void)
{
    paint_rect(&page, (rect_t){10, 20, 30, 5}, PAINT_BLACK);
    black_t found = black(&page);
    TEST_ASSERT_EQUAL_INT(150, found.count);
    TEST_ASSERT_EQUAL_INT(10, found.left);
    TEST_ASSERT_EQUAL_INT(39, found.right);
    TEST_ASSERT_EQUAL_INT(20, found.top);
    TEST_ASSERT_EQUAL_INT(24, found.bottom);
    paint_rect(&page, (rect_t){10, 20, 30, 5}, PAINT_WHITE);
    TEST_ASSERT_EQUAL_INT(0, black(&page).count);
    paint_rect(&page, (rect_t){-50, -50, 1000, 1000}, PAINT_BLACK);
    TEST_ASSERT_EQUAL_INT(WIDTH * HEIGHT, black(&page).count);
}

static void test_box_has_a_border_and_a_white_inside(void)
{
    paint_rect(&page, (rect_t){0, 0, WIDTH, HEIGHT}, PAINT_BLACK);
    paint_box(&page, (rect_t){50, 50, 60, 40}, 6, 3);
    TEST_ASSERT_TRUE(paint_is_black(&page, 52, 70));
    TEST_ASSERT_FALSE(paint_is_black(&page, 53, 70));
    TEST_ASSERT_FALSE(paint_is_black(&page, 106, 70));
    TEST_ASSERT_TRUE(paint_is_black(&page, 107, 70));
}

// La surface de l'anneau en dépend : des secteurs au hasard, petits ou de plus d'un demi-tour.
static void check_sector(random_t *random)
{
    setUp();
    sector_t sector = {.inner = random_between(random, 20, 60), .from = random_between(random, -300, 300) / 100.0f};
    sector.outer = sector.inner + random_between(random, 5, 35);
    sector.to = sector.from + random_between(random, 20, 620) / 100.0f;
    paint_sector(&page, CENTER, sector, PAINT_BLACK);
    float area = (sector.to - sector.from) / 2 * (sector.outer * sector.outer - sector.inner * sector.inner);
    float border = (sector.to - sector.from) * (sector.inner + sector.outer) + 2 * (sector.outer - sector.inner);
    TEST_ASSERT_FLOAT_WITHIN(border / 4 + 4, area, black(&page).count);
    // Le milieu est noir, l'extérieur ne l'est pas.
    float middle = (sector.from + sector.to) / 2, radius = (sector.inner + sector.outer) / 2;
    TEST_ASSERT_TRUE(paint_is_black(&page, lroundf(CENTER.x + radius * sinf(middle)),
                                    lroundf(CENTER.y - radius * cosf(middle))));
    TEST_ASSERT_FALSE(paint_is_black(&page, CENTER.x, CENTER.y));
}

static void test_sectors_have_the_right_place_and_area(void)
{
    random_runs(300, check_sector);
}

static void test_sectors_turn_clockwise_from_the_top(void)
{
    paint_sector(&page, CENTER, (sector_t){40, 60, 0, PI / 2}, PAINT_BLACK);
    black_t found = black(&page);
    TEST_ASSERT_EQUAL_INT(150, found.left);
    TEST_ASSERT_EQUAL_INT(210, found.right);
    TEST_ASSERT_EQUAL_INT(40, found.top);
    TEST_ASSERT_EQUAL_INT(100, found.bottom);
}

static void test_following_sectors_leave_no_gap(void)
{
    paint_sector(&page, CENTER, (sector_t){40, 60, 0.3f, 1.1f}, PAINT_BLACK);
    paint_sector(&page, CENTER, (sector_t){40, 60, 1.1f, 2.5f}, PAINT_BLACK);
    paint_sector(&other, CENTER, (sector_t){40, 60, 0.3f, 2.5f}, PAINT_BLACK);
    TEST_ASSERT_EQUAL_INT(0, count_differences());
}

// Redessiner une partie d'une zone de points ne se voit pas, même sur du noir ou à cheval sur un point.
static void test_dots_join_without_a_seam(void)
{
    paint_rect(&page, (rect_t){0, 0, WIDTH, HEIGHT}, PAINT_DOTS);
    TEST_ASSERT_INT_WITHIN(WIDTH * HEIGHT / 50, WIDTH * HEIGHT / 8, black(&page).count);
    paint_rect(&other, (rect_t){0, 0, WIDTH, HEIGHT}, PAINT_DOTS);
    paint_rect(&page, (rect_t){33, 21, 50, 37}, PAINT_BLACK);
    paint_rect(&page, (rect_t){33, 21, 50, 37}, PAINT_DOTS);
    TEST_ASSERT_EQUAL_INT(0, count_differences());
}

static void test_an_empty_sector_draws_nothing(void)
{
    paint_sector(&page, CENTER, (sector_t){40, 60, 1, 1}, PAINT_BLACK);
    paint_sector(&page, CENTER, (sector_t){40, 60, 1, 0.5f}, PAINT_BLACK);
    TEST_ASSERT_EQUAL_INT(0, black(&page).count);
}

static void test_shapes_larger_than_the_page_are_cut(void)
{
    paint_ring(&page, (point_t){10, 10}, 150, 40);
    paint_sector(&page, (point_t){-20, 250}, (sector_t){30, 400, -1, 3}, PAINT_BLACK);
    paint_text(&page, &font_title, "Objectif", -40, -10, ALIGN_LEFT, PAINT_BLACK);
    paint_text(&page, &font_title, "Objectif", WIDTH - 20, HEIGHT - 5, ALIGN_LEFT, PAINT_BLACK);
    TEST_ASSERT_GREATER_THAN_INT(0, black(&page).count);
}

static void test_text_follows_its_alignment(void)
{
    const char *text = "Modèle";
    int width = paint_text_width(&font_title, text);
    paint_text(&page, &font_title, text, 20, 60, ALIGN_LEFT, PAINT_BLACK);
    paint_text(&other, &font_title, text, 20 + width, 60, ALIGN_RIGHT, PAINT_BLACK);
    TEST_ASSERT_EQUAL_INT(0, count_differences());
    black_t found = black(&page);
    TEST_ASSERT_INT_WITHIN(5, 20, found.left);
    TEST_ASSERT_INT_WITHIN(5, 20 + width, found.right);
    TEST_ASSERT_EQUAL_INT(60 + font_title.cap_height - 1, found.bottom + 0 * width);
}

static void test_names_have_the_letters_of_french(void)
{
    const char *letters = "abcdefghijklmnopqrstuvwxyzàâäæçéèêëîïôöœùûüÿABCDEFGHIJKLMNOPQRSTUVWXYZÀÂÆÇÉÈÊËÎÏÔŒÙÛÜŸ0123456789 '’-–&";
    const font_t *fonts[] = {&font_small, &font_title, &font_arc_name, &font_arc_chosen};
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_TRUE(font_has(fonts[i], letters));
        TEST_ASSERT_FALSE(font_has(fonts[i], "Жаба"));
    }
    TEST_ASSERT_TRUE(font_has(&font_arc_time, "0123456789:"));
}

static void test_broken_utf8_is_skipped_without_reading_too_far(void)
{
    char text[] = {'a', (char)0xc3, 0};
    TEST_ASSERT_FALSE(font_has(&font_small, text));
    TEST_ASSERT_EQUAL_INT(paint_text_width(&font_small, "a"), paint_text_width(&font_small, text));
    char four[] = {(char)0xf0, (char)0x9f, 0}, alone[] = {(char)0x80, 'a', 0};
    TEST_ASSERT_EQUAL_INT(0, paint_text_width(&font_small, four));
    TEST_ASSERT_EQUAL_INT(paint_text_width(&font_small, "a"), paint_text_width(&font_small, alone));
}

// Sur un très grand cercle, un texte en courbe est presque droit : il doit se lire comme le même texte droit, au-dessus
// et au-dessous du cercle.
static void check_flat(bool below)
{
    const float radius = 20000;
    const char *text = "Glacier";
    int y = 100;
    arc_line_t line = {.center = {150, below ? y - radius : y + radius}, .radius = radius, .angle = below ? PI : 0,
                       .below = below, .scale = 1};
    paint_text_arc(&page, &font_title, text, line, ALIGN_CENTER, PAINT_BLACK);
    paint_text(&other, &font_title, text, 150, y - (font_title.cap_height + 1) / 2, ALIGN_CENTER, PAINT_BLACK);
    TEST_ASSERT_GREATER_THAN_INT(1000, black(&other).count);
    TEST_ASSERT_LESS_THAN_INT(black(&other).count / 2, count_differences());
}

static void test_text_reads_left_to_right_above_a_circle(void)
{
    check_flat(false);
}

static void test_text_reads_left_to_right_below_a_circle(void)
{
    check_flat(true);
}

static void test_curved_text_stays_in_its_sector(void)
{
    const float scale = 26.0f / ARC_NAME_SIZE;
    for (int i = 0; i < 8; i++) {
        setUp();
        bool below = i % 2;
        arc_line_t line = {.center = CENTER, .radius = 70, .angle = i * PI / 4, .below = below, .scale = scale};
        paint_text_arc(&page, &font_arc_chosen, "Hiver", line, ALIGN_CENTER, PAINT_BLACK);
        TEST_ASSERT_GREATER_THAN_INT(100, black(&page).count);
        float half = paint_text_arc_angle(&font_arc_chosen, "Hiver", line) / 2, height = font_arc_chosen.cap_height * scale;
        // En blanc, le secteur efface tout le texte.
        paint_sector(&page, CENTER, (sector_t){70 - height, 70 + height, line.angle - half - 0.05f,
                                               line.angle + half + 0.05f}, PAINT_WHITE);
        TEST_ASSERT_EQUAL_INT(0, black(&page).count);
    }
}

// Chaque pixel changé est dans une zone, et les zones ne se recouvrent pas : deux dessins au même endroit abîmeraient
// l'image, voir specs/hardware.md.
static void check_changes(random_t *random)
{
    setUp();
    int spots = random_between(random, 0, 40);
    for (int i = 0; i < spots; i++) {
        paint_rect(&page, (rect_t){random_between(random, 0, WIDTH), random_between(random, 0, HEIGHT),
                                   random_between(random, 1, 30), random_between(random, 1, 4)}, PAINT_BLACK);
    }
    rect_t zones[PAGE_CHANGES_MAX];
    int count = page_changes(&other, &page, zones);
    TEST_ASSERT_LESS_OR_EQUAL_INT(PAGE_CHANGES_MAX, count);
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            int inside = 0;
            for (int i = 0; i < count; i++) {
                inside += x >= zones[i].x && x < zones[i].x + zones[i].w && y >= zones[i].y && y < zones[i].y + zones[i].h;
            }
            TEST_ASSERT_LESS_OR_EQUAL_INT(1, inside);
            TEST_ASSERT_TRUE(inside || !paint_is_black(&page, x, y));
        }
    }
}

static void test_changes_cover_every_difference_once(void)
{
    random_runs(300, check_changes);
}

static void test_changes_are_empty_or_small(void)
{
    rect_t zones[PAGE_CHANGES_MAX];
    TEST_ASSERT_EQUAL_INT(0, page_changes(&other, &page, zones));
    paint_rect(&page, (rect_t){40, 40, 2, 2}, PAINT_BLACK);
    paint_rect(&page, (rect_t){200, 150, 2, 2}, PAINT_BLACK);
    TEST_ASSERT_EQUAL_INT(2, page_changes(&other, &page, zones));
    TEST_ASSERT_EQUAL_INT(PAGE_TILE, zones[0].w);
}

// Un pixel sur deux reste, quelle que soit la place du rectangle. Le reste de la page ne change pas.
static void test_fade_keeps_one_pixel_out_of_two(void)
{
    for (int shift = 0; shift < 2; shift++) {
        rect_t area = {10 + shift, 20, 31, 15};
        paint_clear(&page);
        paint_rect(&page, (rect_t){0, 0, 60, 50}, PAINT_BLACK);
        paint_fade(&page, area);
        for (int y = 0; y < 50; y++) {
            for (int x = 0; x < 60; x++) {
                bool inside = x >= area.x && x < area.x + area.w && y >= area.y && y < area.y + area.h;
                TEST_ASSERT_EQUAL(!inside || (x + y) % 2 == 0, paint_is_black(&page, x, y));
            }
        }
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_rect_covers_its_pixels_and_is_cut_at_the_edges);
    RUN_TEST(test_box_has_a_border_and_a_white_inside);
    RUN_TEST(test_sectors_have_the_right_place_and_area);
    RUN_TEST(test_sectors_turn_clockwise_from_the_top);
    RUN_TEST(test_following_sectors_leave_no_gap);
    RUN_TEST(test_dots_join_without_a_seam);
    RUN_TEST(test_an_empty_sector_draws_nothing);
    RUN_TEST(test_shapes_larger_than_the_page_are_cut);
    RUN_TEST(test_text_follows_its_alignment);
    RUN_TEST(test_names_have_the_letters_of_french);
    RUN_TEST(test_broken_utf8_is_skipped_without_reading_too_far);
    RUN_TEST(test_text_reads_left_to_right_above_a_circle);
    RUN_TEST(test_text_reads_left_to_right_below_a_circle);
    RUN_TEST(test_curved_text_stays_in_its_sector);
    RUN_TEST(test_changes_cover_every_difference_once);
    RUN_TEST(test_changes_are_empty_or_small);
    RUN_TEST(test_fade_keeps_one_pixel_out_of_two);
    return UNITY_END();
}
