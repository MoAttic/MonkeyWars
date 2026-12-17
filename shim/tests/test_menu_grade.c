/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Enhanced Menus colour grade table and its colour maths (n64c_menu_grade). */
#include "ui/n64c_menu_grade.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void hue_sat_val(const uint8_t rgb[3], float *hue, float *sat, float *val)
{
    const float r = rgb[0] / 255.0f, g = rgb[1] / 255.0f, b = rgb[2] / 255.0f;
    const float hi = fmaxf(r, fmaxf(g, b)), lo = fminf(r, fminf(g, b)), span = hi - lo;
    float h = 0.0f;
    if (span > 0.0f) {
        if (hi == r) h = fmodf((g - b) / span, 6.0f);
        else if (hi == g) h = (b - r) / span + 2.0f;
        else h = (r - g) / span + 4.0f;
        h *= 60.0f;
        if (h < 0.0f) h += 360.0f;
    }
    *hue = h;
    *sat = hi > 0.0f ? span / hi : 0.0f;
    *val = hi;
}

static void test_neutral_table_keeps_every_colour(void)
{
    const N64cMenuGrade neutral = {.saturation = 1000, .contrast = 1000};
    for (int r = 0; r < 256; r += 51)
        for (int g = 0; g < 256; g += 51)
            for (int b = 0; b < 256; b += 51) {
                uint8_t rgb[3] = {(uint8_t)r, (uint8_t)g, (uint8_t)b};
                n64c_menu_grade_rgb(&neutral, rgb);
                CHECK(abs(rgb[0] - r) <= 1 && abs(rgb[1] - g) <= 1 && abs(rgb[2] - b) <= 1);
            }
}

static void test_greys_stay_grey_and_black_stays_black(void)
{
    const N64cMenuGrade *g = n64c_menu_grade_default();
    for (int v = 0; v < 256; v += 17) {
        uint8_t rgb[3] = {(uint8_t)v, (uint8_t)v, (uint8_t)v};
        n64c_menu_grade_rgb(g, rgb);
        CHECK(rgb[0] == rgb[1] && rgb[1] == rgb[2]);
    }
    uint8_t black[3] = {0, 0, 0}, white[3] = {255, 255, 255};
    n64c_menu_grade_rgb(g, black);
    n64c_menu_grade_rgb(g, white);
    CHECK(black[0] == black[1] && black[1] == black[2] && black[0] <= 12); /* the lift is small */
    CHECK(white[0] == 255 && white[1] == 255 && white[2] == 255);
}

/* The grade never decides what a colour is from its hue: a brown, a skin tone and a blue of the same saturation and
 * value take the same saturation factor, and no hue moves. */
static void test_every_hue_takes_the_same_grade(void)
{
    for (int hue = 0; hue < 360; hue += 10) {
        /* Equal saturation and value at every hue (HSV 0.5, 0.6). */
        const float h6 = (float)hue / 60.0f, c = 0.6f * 0.5f, x = c * (1.0f - fabsf(fmodf(h6, 2.0f) - 1.0f)), m = 0.6f - c;
        const float rgbf[6][3] = {{c, x, 0}, {x, c, 0}, {0, c, x}, {0, x, c}, {x, 0, c}, {c, 0, x}};
        const float *f = rgbf[(int)h6 % 6];
        const uint8_t before[3] = {(uint8_t)((f[0] + m) * 255.0f + 0.5f), (uint8_t)((f[1] + m) * 255.0f + 0.5f),
                                   (uint8_t)((f[2] + m) * 255.0f + 0.5f)};
        uint8_t rgb[3] = {before[0], before[1], before[2]};
        float h0, s0, v0, h1, s1, v1;
        hue_sat_val(before, &h0, &s0, &v0);
        n64c_menu_grade_rgb(n64c_menu_grade_default(), rgb);
        hue_sat_val(rgb, &h1, &s1, &v1);
        float turn = fabsf(h1 - h0);
        if (turn > 180.0f) turn = 360.0f - turn;
        CHECK(turn < 2.0f);                                                   /* no hue is moved */
        CHECK(fabsf(s1 / s0 - (float)n64c_menu_grade_default()->saturation / 1000.0f) < 0.05f); /* one factor for all */
    }
}

static void test_alpha_is_kept(void)
{
    const N64cMenuGrade *g = n64c_menu_grade_default();
    CHECK((n64c_menu_grade_rgba(g, 0x8A5A2A40u) & 0xFF) == 0x40);
    CHECK((n64c_menu_grade_5551(g, 0x0001) & 1) == 1 && (n64c_menu_grade_5551(g, 0x0000) & 1) == 0);
}

static void test_the_default_is_one_small_table(void)
{
    const N64cMenuGrade *g = n64c_menu_grade_default();
    CHECK(g == n64c_menu_grade_default());
    CHECK(g->saturation > 1000 && g->contrast > 1000);
    CHECK(sizeof *g == 3 * sizeof(int));
}

int main(void)
{
    test_neutral_table_keeps_every_colour();
    test_greys_stay_grey_and_black_stays_black();
    test_every_hue_takes_the_same_grade();
    test_alpha_is_kept();
    test_the_default_is_one_small_table();
    if (fails)
        return 1;
    puts("n64c_menu_grade: ok");
    return 0;
}
