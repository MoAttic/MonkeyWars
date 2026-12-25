/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu rock grade (saturation 1.30, contrast 1.12, lift 0.02) and the soft edge shadow of a rock screen. */
#include "menu_grade.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_checks;
static int g_failures;

static void check(int cond, const char *msg) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failures;
    }
}

static int near_f(float a, float b, float eps) {
    return fabsf(a - b) <= eps;
}

static float saturation(const uint8_t rgb[3]) {
    const int hi = rgb[0] > rgb[1] ? (rgb[0] > rgb[2] ? rgb[0] : rgb[2]) : (rgb[1] > rgb[2] ? rgb[1] : rgb[2]);
    const int lo = rgb[0] < rgb[1] ? (rgb[0] < rgb[2] ? rgb[0] : rgb[2]) : (rgb[1] < rgb[2] ? rgb[1] : rgb[2]);
    return hi ? (float)(hi - lo) / (float)hi : 0.0f;
}

static void test_grade(void) {
    check(MENU_GRADE_SATURATION == 1300 && MENU_GRADE_CONTRAST == 1120 && MENU_GRADE_LIFT == 20,
          "the grade is the native saturation, contrast and lift");
    uint8_t black[3] = {0, 0, 0};
    menu_grade_rgb(black);
    check(black[0] == black[1] && black[1] == black[2], "black stays a grey");
    uint8_t grey[3] = {128, 128, 128};
    menu_grade_rgb(grey);
    check(grey[0] == grey[1] && grey[1] == grey[2] && grey[0] == 133, "a mid grey takes contrast and the lift and no hue");
    uint8_t white[3] = {255, 255, 255};
    menu_grade_rgb(white);
    check(white[0] == 255 && white[1] == 255 && white[2] == 255, "white stays white");
    uint8_t stone[3] = {150, 110, 70};
    const float before = saturation(stone);
    menu_grade_rgb(stone);
    check(near_f(saturation(stone), before * 1.3f, 0.02f), "a stone brown gains 30 percent saturation");
    check(stone[0] > 150 && stone[0] > stone[1] && stone[1] > stone[2], "the grade keeps the order of the channels");
    uint8_t dark[3] = {60, 40, 20};
    menu_grade_rgb(dark);
    check(dark[0] < 60, "contrast pulls a dark colour darker");
    uint8_t px[8] = {150, 110, 70, 77, 128, 128, 128, 255};
    menu_grade_image(px, 2);
    check(px[3] == 77 && px[7] == 255 && px[0] == stone[0] && px[1] == stone[1] && px[2] == stone[2] && px[4] == 133,
          "an image grades every texel and leaves its alpha");
}

static void test_shadow_light(void) {
    static const float shapes[][2] = {{1337, 777}, {419, 1999}, {20000, 10984}, {1, 1}, {1280, 720}};
    for (size_t i = 0; i < sizeof shapes / sizeof shapes[0]; ++i) {
        const float w = shapes[i][0], h = shapes[i][1];
        const float band = (float)MENU_SHADOW_BAND / 100.0f * fminf(w, h);
        check(near_f(menu_shadow_light(w * 0.5f, h * 0.5f, w, h), 1.0f, 1e-4f), "the middle keeps its full light");
        check(near_f(menu_shadow_light(0, 0, w, h), 1.0f - (float)MENU_SHADOW_STRENGTH / 100.0f, 1e-4f) &&
                  near_f(menu_shadow_light(w, h, w, h), menu_shadow_light(0, 0, w, h), 1e-4f),
              "a corner is the darkest and the four corners match");
        check(near_f(menu_shadow_light(0, h * 0.5f, w, h), 1.0f - (float)MENU_SHADOW_STRENGTH / 100.0f, 1e-4f) &&
                  near_f(menu_shadow_light(w * 0.5f, 0, w, h), menu_shadow_light(0, h * 0.5f, w, h), 1e-4f),
              "an edge midpoint of a long side and of a short side are as dark as each other");
        check(near_f(menu_shadow_light(band, h * 0.5f, w, h), 1.0f, 1e-3f) &&
                  near_f(menu_shadow_light(w * 0.5f, band, w, h), 1.0f, 1e-3f),
              "the band is the same share of the short side from every edge");
        check(menu_shadow_light(band * 0.5f, h * 0.5f, w, h) < 1.0f && menu_shadow_light(band * 0.5f, h * 0.5f, w, h) > 0.84f,
              "the falloff is smooth inside the band");
        check(near_f(menu_shadow_light(w * 0.25f, h * 0.5f, w, h), menu_shadow_light(w * 0.75f, h * 0.5f, w, h), 1e-4f),
              "the shadow is symmetric");
    }
}

static void test_shadow_image(void) {
    enum { SIZE = 2 * MENU_SHADOW_EDGE + MENU_SHADOW_CORE };
    uint8_t *img = calloc((size_t)SIZE * SIZE, 4);
    check(img != nullptr, "the picture allocates");
    if (!img)
        return;
    menu_shadow_image(img);
    const uint8_t max_alpha = (uint8_t)lroundf((float)MENU_SHADOW_STRENGTH / 100.0f * 255.0f);
    int core_clear = 1, black = 1, mirrored = 1;
    for (int y = 0; y < SIZE; ++y)
        for (int x = 0; x < SIZE; ++x) {
            const uint8_t *p = img + 4 * ((size_t)y * SIZE + (size_t)x);
            black = black && p[0] == 0 && p[1] == 0 && p[2] == 0;
            const uint8_t *q = img + 4 * ((size_t)(SIZE - 1 - y) * SIZE + (size_t)(SIZE - 1 - x));
            mirrored = mirrored && p[3] == q[3];
            if (x >= MENU_SHADOW_EDGE && x < MENU_SHADOW_EDGE + MENU_SHADOW_CORE && y >= MENU_SHADOW_EDGE &&
                y < MENU_SHADOW_EDGE + MENU_SHADOW_CORE)
                core_clear = core_clear && p[3] == 0;
        }
    check(black && mirrored && core_clear, "the picture is black, mirrored corner to corner and clear in the core");
    check(img[3] >= max_alpha - 1 && img[3] <= max_alpha, "the outer corner holds the full strength");
    const uint8_t *edge_mid = img + 4 * ((size_t)(SIZE / 2) * SIZE);
    check(edge_mid[3] >= max_alpha - 3, "the outer edge strip holds the full strength along its length");
    check(img[4 * ((size_t)(SIZE / 2) * SIZE + MENU_SHADOW_EDGE - 1) + 3] < 2, "the falloff reaches clear at the band's inner edge");
    free(img);
}

/* A position or a window that is not a finite number darkens nothing, and a missing picture is left alone. */
static void test_broken_input(void) {
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        check(menu_shadow_light(bad[i], 5, 1337, 777) == 1.0f && menu_shadow_light(5, bad[i], 1337, 777) == 1.0f &&
                  menu_shadow_light(5, 5, bad[i], 777) == 1.0f && menu_shadow_light(5, 5, 1337, bad[i]) == 1.0f,
              "a NaN or an infinity never reaches the picture");
    check(menu_shadow_light(-1e30f, 1e30f, 419, 1999) == menu_shadow_light(0, 1999, 419, 1999),
          "a position far outside reads as the nearest edge");
    menu_grade_rgb(nullptr);
    menu_grade_image(nullptr, 4);
    menu_shadow_image(nullptr);
    uint8_t px[4] = {150, 110, 70, 9};
    menu_grade_image(px, SIZE_MAX);
    check(px[0] == 150 && px[3] == 9, "a texel count no buffer holds grades nothing");
}

int main(void) {
    test_broken_input();
    test_grade();
    test_shadow_light();
    test_shadow_image();
    printf("menu_grade: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures ? 1 : 0;
}
