// SPDX-License-Identifier: MPL-2.0
#include "reference.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lodepng.h"
#include "unity.h"

#define FRAME_GAP 10    // Blanc entre l'écart et le cadre qui le montre.
#define FRAME_WIDTH 2

static const char LOGO_NOTICE[] =
    "Copyright 2026, Benoît Marchal\n"
    "chaudavant logo. Not covered by the MPL: please create your own.\n"
    "See https://chaudavant.com/#logo";

// Image ---------------------------------------------------------------------------------------

image_t image_create(int width, int height)
{
    TEST_ASSERT_TRUE_MESSAGE(width > 0 && height > 0, "Image vide");
    image_t image = {.width = width, .height = height, .pixels = malloc((size_t)width * height)};
    TEST_ASSERT_NOT_NULL(image.pixels);
    memset(image.pixels, IMAGE_WHITE, (size_t)width * height);
    return image;
}

void image_free(image_t *image)
{
    free(image->pixels);
    *image = (image_t){0};
}

static bool is_inside(const image_t *image, int x, int y)
{
    return x >= 0 && y >= 0 && x < image->width && y < image->height;
}

uint8_t image_get(const image_t *image, int x, int y)
{
    TEST_ASSERT_TRUE_MESSAGE(is_inside(image, x, y), "Pixel hors de l'image");
    return image->pixels[(size_t)y * image->width + x];
}

void image_set(image_t *image, int x, int y, uint8_t shade)
{
    TEST_ASSERT_TRUE_MESSAGE(is_inside(image, x, y), "Pixel hors de l'image");
    image->pixels[(size_t)y * image->width + x] = shade;
}

bool image_equal(const image_t *a, const image_t *b)
{
    return a->width == b->width && a->height == b->height &&
           memcmp(a->pixels, b->pixels, (size_t)a->width * a->height) == 0;
}

image_t image_read(const char *path)
{
    unsigned width = 0, height = 0;
    image_t image = {0};
    if (lodepng_decode_file(&image.pixels, &width, &height, path, LCT_GREY, 8) != 0) {
        free(image.pixels);
        return (image_t){0};
    }
    image.width = width;
    image.height = height;
    return image;
}

// PNG -----------------------------------------------------------------------------------------

bool reference_write(const image_t *image, const char *path, reference_kind_t kind)
{
    LodePNGState state;
    lodepng_state_init(&state);
    // Un bit par pixel si l'image est en noir et blanc : lodepng choisit seul le plus petit format.
    state.info_raw.colortype = LCT_GREY;
    state.info_raw.bitdepth = 8;
    state.encoder.text_compression = 0;  // La mention du logo se lit telle quelle dans le fichier.
    unsigned char *png = NULL;
    size_t size = 0;
    unsigned error = kind == REFERENCE_WITH_LOGO
                         ? lodepng_add_itext(&state.info_png, "Copyright", "", "", LOGO_NOTICE)
                         : 0;
    error = error ? error : lodepng_encode(&png, &size, image->pixels, image->width, image->height, &state);
    error = error ? error : lodepng_save_file(png, size, path);
    free(png);
    lodepng_state_cleanup(&state);
    return error == 0;
}

// Différence ------------------------------------------------------------------------------------

static bool make_folder(const char *path)
{
    return mkdir(path, 0777) == 0 || errno == EEXIST;
}

static void output_path(char *path, size_t size, const char *folder, const char *name, const char *suffix)
{
    int length = snprintf(path, size, "%s/%s-%s.png", folder, name, suffix);
    TEST_ASSERT_TRUE_MESSAGE(length > 0 && (size_t)length < size, "Chemin trop long");
}

static void set_color(uint8_t *rgb, uint8_t red, uint8_t green, uint8_t blue)
{
    rgb[0] = red;
    rgb[1] = green;
    rgb[2] = blue;
}

// L'écran en gris clair, les pixels ajoutés en bleu, les pixels retirés en rouge, et un cadre orange
// autour : un seul pixel différent se voit ainsi.
static bool write_difference(const image_t *expected, const image_t *actual, const difference_t *difference,
                             const char *path)
{
    int width = actual->width, height = actual->height;
    uint8_t *rgb = malloc((size_t)width * height * 3);
    TEST_ASSERT_NOT_NULL(rgb);
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint8_t *pixel = &rgb[((size_t)y * width + x) * 3];
            uint8_t before = image_get(expected, x, y), after = image_get(actual, x, y);
            int out_x = x < difference->left ? difference->left - x : x > difference->right ? x - difference->right : 0;
            int out_y = y < difference->top ? difference->top - y : y > difference->bottom ? y - difference->bottom : 0;
            int out = out_x > out_y ? out_x : out_y;
            if (before != after) {
                set_color(pixel, before > after ? 0 : 220, 0, before > after ? 255 : 0);
            } else if (out > FRAME_GAP && out <= FRAME_GAP + FRAME_WIDTH) {
                set_color(pixel, 255, 140, 0);
            } else {
                uint8_t light = 200 + after * 55 / 255;
                set_color(pixel, light, light, light);
            }
        }
    }
    unsigned error = lodepng_encode_file(path, rgb, width, height, LCT_RGB, 8);
    free(rgb);
    return error == 0;
}

static difference_t find_difference(const image_t *expected, const image_t *actual)
{
    difference_t difference = {
        .has_reference = expected->width > 0,
        .same_size = expected->width == actual->width && expected->height == actual->height,
        .left = actual->width,
        .top = actual->height,
        .right = -1,
        .bottom = -1,
    };
    for (int y = 0; difference.same_size && y < actual->height; y++) {
        for (int x = 0; x < actual->width; x++) {
            if (image_get(expected, x, y) != image_get(actual, x, y)) {
                difference.count++;
                difference.left = x < difference.left ? x : difference.left;
                difference.right = x > difference.right ? x : difference.right;
                difference.top = y < difference.top ? y : difference.top;
                difference.bottom = y;
            }
        }
    }
    return difference;
}

difference_t reference_compare(const image_t *image, const char *path, const char *folder, const char *name,
                               reference_kind_t kind)
{
    static const char *const SUFFIXES[] = {"expected", "actual", "difference"};
    char paths[3][512];
    for (int i = 0; i < 3; i++) {
        output_path(paths[i], sizeof(paths[i]), folder, name, SUFFIXES[i]);
        remove(paths[i]);  // Ne pas laisser l'écart d'un essai précédent.
    }
    image_t expected = image_read(path);
    difference_t difference = find_difference(&expected, image);
    if (!difference.same_size || difference.count) {
        bool written = make_folder(folder) && reference_write(image, paths[1], kind);
        if (difference.has_reference) {
            written = written && reference_write(&expected, paths[0], kind);
        }
        if (difference.same_size) {
            written = written && write_difference(&expected, image, &difference, paths[2]);
        }
        if (!written) {
            fprintf(stderr, "Images non écrites dans %s\n", folder);
        }
    }
    image_free(&expected);
    return difference;
}

void reference_check(const image_t *image, const char *name, reference_kind_t kind)
{
    char path[512], message[1200];
    int length = snprintf(path, sizeof(path), "%s/%s.png", REFERENCE_DIR, name);
    TEST_ASSERT_TRUE_MESSAGE(length > 0 && (size_t)length < sizeof(path), "Chemin trop long");
    for (int64_t i = 0; i < (int64_t)image->width * image->height; i++) {
        if (image->pixels[i] != IMAGE_BLACK && image->pixels[i] != IMAGE_WHITE) {
            snprintf(message, sizeof(message), "%s : un pixel gris en %d,%d", name, (int)(i % image->width),
                     (int)(i / image->width));
            TEST_FAIL_MESSAGE(message);
        }
    }
    difference_t difference = reference_compare(image, path, DIFFERENCE_DIR, name, kind);
    if (difference.same_size && !difference.count) {
        return;
    }
    const char *update = getenv("UPDATE_REFERENCES");
    if (update && strcmp(update, "1") == 0) {
        TEST_ASSERT_TRUE_MESSAGE(make_folder(REFERENCE_DIR) && reference_write(image, path, kind), path);
        printf("Référence %s : %s\n", difference.has_reference ? "remplacée" : "créée", path);
        return;
    }
    if (!difference.has_reference) {
        snprintf(message, sizeof(message), "%s : pas d'image de référence. L'écran dessiné est dans %s", name,
                 DIFFERENCE_DIR);
    } else if (!difference.same_size) {
        snprintf(message, sizeof(message), "%s : la taille de l'écran a changé. Images dans %s", name,
                 DIFFERENCE_DIR);
    } else {
        snprintf(message, sizeof(message), "%s : %d pixels différents, de %d,%d à %d,%d. Images dans %s", name,
                 difference.count, difference.left, difference.top, difference.right, difference.bottom,
                 DIFFERENCE_DIR);
    }
    TEST_FAIL_MESSAGE(message);
}
