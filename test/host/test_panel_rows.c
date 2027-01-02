// SPDX-License-Identifier: MPL-2.0
// Le passage de la page au panneau : rotation et 4 bits par pixel, comparés à une lecture pixel par pixel.
#include <string.h>

#include "panel_rows.h"
#include "random_runs.h"
#include "unity.h"

#define WIDTH PANEL_HEIGHT // La page est en portrait.
#define HEIGHT PANEL_WIDTH
#define UNTOUCHED 0xa5

static uint8_t bits[PAGE_BYTES(WIDTH, HEIGHT)];
static const page_t page = {WIDTH, HEIGHT, bits};

void setUp(void)
{
}

void tearDown(void)
{
}

static void check(rect_t zone)
{
    panel_area_t area = panel_area(zone);
    TEST_ASSERT_EQUAL_INT(0, area.x % 4);
    TEST_ASSERT_EQUAL_INT(0, area.w % 4);
    TEST_ASSERT_TRUE(area.x <= zone.y && area.x + area.w >= zone.y + zone.h);
    TEST_ASSERT_EQUAL_INT(zone.w, area.h);
    int y = area.y;
    while (y < area.y + area.h) {
        static uint8_t rows[PANEL_ROWS_MAX * PANEL_WIDTH / 2 + 1];
        memset(rows, UNTOUCHED, sizeof(rows));
        int count = panel_rows(&page, area, y, rows);
        TEST_ASSERT_TRUE(count >= 1 && count <= PANEL_ROWS_MAX && y + count <= area.y + area.h);
        for (int i = 0; i < count * area.w; i++) {
            int shade = i % 2 ? rows[i / 2] & 0x0f : rows[i / 2] >> 4;
            bool black = paint_is_black(&page, WIDTH - 1 - (y + i / area.w), area.x + i % area.w);
            TEST_ASSERT_EQUAL_INT(black ? 0 : 15, shade);
        }
        TEST_ASSERT_EQUAL_HEX8(UNTOUCHED, rows[count * area.w / 2]);
        y += count;
    }
}

static void any_zone(random_t *random)
{
    for (size_t i = 0; i < sizeof(bits); i++) {
        bits[i] = random_chance(random, 50) ? 0 : random_between(random, 0, 255);
    }
    int x = random_between(random, 0, WIDTH - 1), y = random_between(random, 0, HEIGHT - 1);
    check((rect_t){x, y, random_between(random, 1, WIDTH - x), random_between(random, 1, HEIGHT - y)});
}

static void test_any_zone_reaches_the_panel_unchanged(void)
{
    random_runs(50, any_zone);
}

static void test_the_whole_page_reaches_the_panel_unchanged(void)
{
    for (size_t i = 0; i < sizeof(bits); i++) {
        bits[i] = i * 37 >> 3;
    }
    check((rect_t){0, 0, WIDTH, HEIGHT});
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_any_zone_reaches_the_panel_unchanged);
    RUN_TEST(test_the_whole_page_reaches_the_panel_unchanged);
    return UNITY_END();
}
