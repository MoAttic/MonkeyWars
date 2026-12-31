/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_glass_shade.c
 * @brief The pictures of the floating glass panel: a worn line that closes with cut corners, a bar with no border and arrows with a glow.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../glass_shade.h"
#include "motech/status.h"

enum { STONE = 64 };
static uint8_t s_stone[STONE * STONE * 4];
static const MoTechImage k_rock = {STONE, STONE, s_stone};

/** One of the pictures. */
typedef struct Picture {
    uint8_t *rgba;
    uint32_t w, h;
} Picture;

/** Makes a picture. */
static Picture made(const char *key) {
    Picture picture = {0};
    Test_Check(GlassShade_Compose(key, &k_rock, &picture.rgba, &picture.w, &picture.h) == MOTECH_OK && picture.w > 0 && picture.h > 0, "the picture is made");
    return picture;
}

/** The texel at a place given as shares of a picture. */
static const uint8_t *texel_at(const Picture *picture, float x, float y) {
    const uint32_t column = (uint32_t)(x * (float)picture->w), row = (uint32_t)(y * (float)picture->h);
    return picture->rgba + 4 * ((size_t)row * picture->w + column);
}

/** The line closes round the panel, has cut corners, is clear inside, keeps its width and is bronze and worn. */
static void check_line(const char *key, GlassShape shape) {
    Picture line = made(key);
    const float cell = (float)line.w / shape.wide, middle = 0.5f * shape.line;
    Test_Check(fabsf((float)line.h / cell - shape.high) < 0.2f, "it has the shape of its panel");
    int bright = 0, rubbed = 0, taken = 0;
    for (float x = shape.slope; x < shape.wide - shape.slope; x += 0.5f) {
        const uint8_t *top = texel_at(&line, x / shape.wide, middle / shape.high), *foot = texel_at(&line, x / shape.wide, 1.0f - middle / shape.high);
        Test_Check(top[3] > 230 && foot[3] > 230, "the top and the foot run through");
        Test_Check(top[0] >= top[1] && top[1] >= top[2], "in bronze");
        bright += top[0] > 150;
        rubbed += top[0] < 110;
        taken++;
    }
    Test_Check(bright > taken / 10 && rubbed > taken / 10, "which is rubbed off in places and left in others");
    for (float y = shape.slope; y < shape.high - shape.slope; y += 0.5f) {
        Test_Check(texel_at(&line, middle / shape.wide, y / shape.high)[3] > 230 && texel_at(&line, 1.0f - middle / shape.wide, y / shape.high)[3] > 230,
                   "and so do the sides");
    }
    for (int corner = 0; corner < 4; corner++) {
        const bool right = corner % 2 != 0, low = corner / 2 != 0;
        /* the middle of the slope, half a line inside its edge */
        const float in = 0.5f * shape.slope + middle * 0.70710678f, x = in / shape.wide, y = in / shape.high;
        Test_Check(texel_at(&line, right ? 0.9999f : 0.0f, low ? 0.9999f : 0.0f)[3] == 0, "a corner is cut off");
        Test_Check(texel_at(&line, right ? 1.0f - x : x, low ? 1.0f - y : y)[3] > 230, "by a slope of the same line");
    }
    int solid = 0;
    for (uint32_t row = 0; row < line.h / 2; row++) {
        solid += line.rgba[4 * ((size_t)row * line.w + line.w / 2) + 3] > 127;
    }
    Test_Check((float)solid > 0.6f * shape.line * cell && (float)solid <= shape.line * cell, "it is as wide as it says, never a hair");
    Test_Check(texel_at(&line, 0.5f, 0.5f)[3] == 0, "nothing lies inside it");
    free(line.rgba);
}

/** The bar is dark glass with soft ends and no border, and its light is yellow and lets it show through. */
static void check_bar(void) {
    Picture bar = made(GLASS_SHADE_BAR), lit = made(GLASS_SHADE_BAR_LIT);
    const uint8_t *dark = texel_at(&bar, 0.5f, 0.5f), *yellow = texel_at(&lit, 0.5f, 0.5f);
    Test_Check(dark[0] < 24 && dark[1] < 24 && dark[2] < 24 && dark[3] > 200, "the bar is dark glass");
    Test_Check(yellow[0] > 180 && yellow[1] > 120 && yellow[2] < 80 && yellow[3] > 80 && yellow[3] < 180, "its light is a yellow background");
    for (uint32_t y = 0; y < bar.h; y++) {
        for (uint32_t x = 0; x < bar.w; x++) {
            const uint8_t *at = bar.rgba + 4 * ((size_t)y * bar.w + x), *light = lit.rgba + 4 * ((size_t)y * lit.w + x);
            const bool edge = x == 0 || y == 0 || x + 1 == bar.w || y + 1 == bar.h;
            Test_Check(at[0] < 64 && (!edge || (at[3] < 24 && light[3] < 24)), "neither has a line round it");
        }
    }
    Test_Check(texel_at(&lit, 0.5f, 0.12f)[3] < yellow[3], "the light is strongest along the middle and draws no edge");
    free(bar.rgba);
    free(lit.rgba);
}

/** Two arrows that mirror each other. Under the pointer the gold is brighter and a soft glow comes round it that ends in the picture. */
static void check_arrows(void) {
    Picture left = made(GLASS_SHADE_ARROW_LEFT), right = made(GLASS_SHADE_ARROW_RIGHT), lit = made(GLASS_SHADE_ARROW_LIT_LEFT),
            other = made(GLASS_SHADE_ARROW_LIT_RIGHT);
    const float wide = GLASS_ARROW_WIDE + 2.0f * GLASS_ARROW_ROOM, tall = 1.0f + 2.0f * GLASS_ARROW_ROOM;
    Test_Check(fabsf((float)left.w / (float)left.h - wide / tall) < 0.02f && lit.w == left.w && right.h == left.h && other.w == left.w, "all have one shape");
    int gold = 0, brighter = 0, glows = 0;
    for (uint32_t y = 0; y < left.h; y++) {
        for (uint32_t x = 0; x < left.w; x++) {
            const uint8_t *at = left.rgba + 4 * ((size_t)y * left.w + x), *light = lit.rgba + 4 * ((size_t)y * left.w + x);
            Test_Check(right.rgba[4 * ((size_t)y * left.w + left.w - 1 - x) + 3] == at[3] && other.rgba[4 * ((size_t)y * left.w + left.w - 1 - x) + 3] == light[3],
                       "the right one mirrors the left one");
            const bool edge = x == 0 || y == 0 || x + 1 == left.w || y + 1 == left.h;
            Test_Check(!edge || light[3] < 12, "the glow ends inside the picture");
            gold += at[3] == 255;
            brighter += at[3] == 255 && light[1] > at[1];
            glows += at[3] == 0 && light[3] > 0;
            Test_Check(at[3] != 0 || light[3] < 128, "and is subtle");
        }
    }
    Test_Check(gold > 0 && brighter > gold * 9 / 10 && glows > gold / 2, "it is brighter under the pointer and glows");
    /* the tip of the left one points left: its gold starts at the room of the glow, in the middle row */
    const float tip = GLASS_ARROW_ROOM / wide;
    Test_Check(texel_at(&left, tip + 0.08f, 0.5f)[3] == 255 && texel_at(&left, tip + 0.08f, 0.35f)[3] == 0, "the left one points left");
    free(left.rgba);
    free(right.rgba);
    free(lit.rgba);
    free(other.rgba);
}

int main(void) {
    for (int stone = 0; stone < 2; stone++) { /* an even stone, then one with a grain */
        for (int i = 0; i < STONE * STONE * 4; i++) {
            s_stone[i] = (uint8_t)(stone == 0 ? 120 : 90 + i / 4 * 29 % 60);
        }
        check_line(GLASS_SHADE_LINE, GLASS_SHAPE_LARGE);
        check_line(GLASS_SHADE_LINE_SMALL, GLASS_SHAPE_SMALL);
    }
    check_bar();
    check_arrows();
    Picture none = {0};
    Test_Check(GlassShade_Compose("glass/none", &k_rock, &none.rgba, &none.w, &none.h) == MOTECH_ERR_NOT_FOUND && none.rgba == nullptr, "no other key makes one");
    return 0;
}
