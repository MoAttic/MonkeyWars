/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ui_shade.c
 * @brief The fade curve of the veil against the measured mockup, the pictures made from it and the tab of a grid that scrolls.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "motech/status.h"
#include "../ui_shade.h"

/** The luminance of the stone a veil blends toward, and what is left of a luminance under it. */
static float veiled(float lum, float u) {
    const float a = UI_ShadeVeilAlpha(u);
    return lum * (1.0f - a) + 16.6f * a;
}

/** The change of a luminance under the veil, in parts of 100. */
static float change(float lum, float u) {
    return 100.0f * (veiled(lum, u) - lum) / lum;
}

static void check_veil_curve(void) {
    Test_Check(UI_ShadeVeilAlpha(0.0f) == 0.0f && UI_ShadeVeilAlpha(-1.0f) == 0.0f, "the veil is clear at the grid");
    Test_Check(UI_ShadeVeilAlpha(2.0f) == UI_ShadeVeilAlpha(1.0f), "a way past the console is the console");
    for (int i = 1; i <= 100; i++)
        Test_Check(UI_ShadeVeilAlpha((float)i / 100.0f) >= UI_ShadeVeilAlpha((float)(i - 1) / 100.0f),
                   "the veil never lightens on the way out");
    /* The amber bars the mockup was measured on: the middle of the bay and beside each console. */
    Test_Check(fabsf(change(51.2f, 0.26f) + 33.0f) <= 2.0f, "mid bay drops 33 in 100");
    Test_Check(change(47.3f, 0.82f) <= -49.0f && change(47.3f, 0.82f) >= -56.0f, "beside the left console drops 52 to 55");
    Test_Check(change(50.8f, 0.82f) <= -51.0f && change(50.8f, 0.82f) >= -56.0f, "beside the right console drops 52 to 55");
    Test_Check(veiled(47.3f, 1.0f) >= 0.45f * 47.3f && veiled(50.8f, 1.0f) >= 0.44f * 50.8f,
               "an amber border keeps 45 in 100 at the console itself");
}

static void check_pictures(void) {
    uint8_t *rgba = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose("shade/none", &rgba, &w, &h) == MOTECH_ERR_NOT_FOUND && rgba == nullptr,
               "an unknown key makes nothing");

    Test_Check(UI_ShadeCompose(UI_SHADE_VEIL_LEFT, &rgba, &w, &h) == MOTECH_OK && h == 1, "a veil is one row");
    /* The middle of the texel beside the grid is a half texel out, so it carries a few steps of alpha. */
    Test_Check(rgba[3] > 200 && rgba[4 * (w - 1) + 3] <= 4, "the left veil is all but clear at the grid");
    free(rgba);
    Test_Check(UI_ShadeCompose(UI_SHADE_VEIL_RIGHT, &rgba, &w, &h) == MOTECH_OK, "the right veil is made");
    Test_Check(rgba[3] <= 4 && rgba[4 * (w - 1) + 3] > 200, "the right veil mirrors the left");
    free(rgba);
}

/** A texel of a picture of the tab, by cells from its outer edge and from the top of the tab. */
static const uint8_t *tab_texel(const uint8_t *rgba, uint32_t w, float x, float y) {
    const float cell = (float)w / (float)(UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE);
    const uint32_t column = (uint32_t)(x * cell), row = (uint32_t)((y + (float)UI_SHADE_TAB_FADE) * cell);
    return rgba + 4 * (size_t)(row * w + column);
}

/** The tab is solid steel with an amber arrow, its corners are cut, a black shadow fades around it and scanlines cross it. */
static void check_tab(void) {
    static constexpr float MIDDLE = 0.5f * (float)UI_SHADE_TAB_HIGH;
    uint8_t *tab = nullptr, *turned = nullptr, *lit = nullptr;
    uint32_t w = 0, h = 0, w2 = 0, h2 = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_TAB_LEFT, &tab, &w, &h) == MOTECH_OK &&
                   w * (uint32_t)(UI_SHADE_TAB_HIGH + 2 * UI_SHADE_TAB_FADE) == h * (uint32_t)(UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE),
               "the picture has the shape of its box");
    const uint8_t *steel = tab_texel(tab, w, 7.0f, 3.1f), *arrow = tab_texel(tab, w, 7.5f, MIDDLE + 0.1f);
    Test_Check(steel[3] == 255 && abs(steel[0] - steel[2]) < 10 && steel[0] > 50 && steel[0] < 110, "the tab is grey steel");
    Test_Check(arrow[3] == 255 && arrow[0] > 2 * arrow[2], "with an amber arrow");
    const uint8_t *near = tab_texel(tab, w, 11.7f, MIDDLE), *far = tab_texel(tab, w, 15.0f, MIDDLE), *end = tab_texel(tab, w, 16.9f, MIDDLE);
    Test_Check(near[3] > far[3] && near[3] <= 102 && far[3] > 0 && end[3] <= 2, "the shadow clears away from the tab");
    Test_Check(far[0] == 0 && far[1] == 0 && far[2] == 0, "and is black");
    Test_Check(tab_texel(tab, w, 10.8f, 0.2f)[3] <= 102, "the corner toward the grid is cut");
    const uint8_t *light = tab_texel(tab, w, 7.0f, 4.1f), *line = tab_texel(tab, w, 7.0f, 4.6f);
    Test_Check(line[0] < light[0] && line[0] * 10 >= light[0] * 7, "a scanline takes a fifth of the light");

    Test_Check(UI_ShadeCompose(UI_SHADE_TAB_RIGHT, &turned, &w2, &h2) == MOTECH_OK && w2 == w && h2 == h, "the right tab is as large");
    bool mirrored = true;
    for (uint32_t i = 0; i < w * h; i++)
        mirrored = mirrored && memcmp(tab + 4 * (size_t)i, turned + 4 * (size_t)(i / w * w + w - 1 - i % w), 4) == 0;
    Test_Check(mirrored, "and is the left one turned around");

    Test_Check(UI_ShadeCompose(UI_SHADE_TAB_LIT_LEFT, &lit, &w2, &h2) == MOTECH_OK && w2 == w && h2 == h, "the light covers the tab");
    const uint8_t *bright = tab_texel(lit, w, 7.5f, MIDDLE + 0.1f), *glass = tab_texel(lit, w, 12.0f, MIDDLE);
    Test_Check(bright[3] == 255 && bright[0] > arrow[0] + 60, "the arrow is brighter in it");
    Test_Check(glass[3] == 0 && tab_texel(lit, w, 7.0f, 1.0f)[3] == 0, "it leaves the glass and the steel clear");
    free(tab);
    free(turned);
    free(lit);
}

/** Tells whether a texel has a solid one within six texels, as the edge and the sharp corners of a crisp shape do and a halo does not. */
static bool hugs_solid(const uint8_t *rgba, int w, int h, int x, int y) {
    for (int row = y - 6; row <= y + 6; row++)
        for (int column = x - 6; column <= x + 6; column++)
            if (row >= 0 && row < h && column >= 0 && column < w && rgba[4 * (row * w + column) + 3] == 255)
                return true;
    return false;
}

/** The light of every tab is its bright arrow alone. */
static void check_lights_are_crisp(void) {
    static const char *const keys[] = {UI_SHADE_TAB_LIT_LEFT,         UI_SHADE_TAB_LIT_RIGHT, UI_SHADE_TAB_NARROW_LIT_LEFT,
                                       UI_SHADE_TAB_NARROW_LIT_RIGHT, UI_SHADE_TAB_LIT_UP,    UI_SHADE_TAB_LIT_DOWN};
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        uint8_t *lit = nullptr;
        uint32_t w = 0, h = 0;
        Test_Check(UI_ShadeCompose(keys[i], &lit, &w, &h) == MOTECH_OK, "the light is made");
        int solid = 0, halo = 0;
        for (int at = 0; at < (int)(w * h); at++) {
            solid += lit[4 * at + 3] == 255;
            halo += lit[4 * at + 3] > 0 && !hugs_solid(lit, (int)w, (int)h, at % (int)w, at / (int)w);
        }
        Test_Check(solid > 0 && halo == 0, "a light has no halo round its arrow");
        free(lit);
    }
}

/** The narrow tab is the same steel and arrow in 8 cells. Nothing of it or of its light passes its edge toward the grid. */
static void check_narrow_tab(void) {
    static constexpr float MIDDLE = 0.5f * (float)UI_SHADE_TAB_HIGH;
    static const char *const keys[] = {UI_SHADE_TAB_NARROW_LEFT, UI_SHADE_TAB_NARROW_RIGHT, UI_SHADE_TAB_NARROW_LIT_LEFT,
                                       UI_SHADE_TAB_NARROW_LIT_RIGHT};
    uint8_t *made[4] = {nullptr};
    uint32_t w = 0, h = 0;
    for (int i = 0; i < 4; i++) {
        Test_Check(UI_ShadeCompose(keys[i], &made[i], &w, &h) == MOTECH_OK &&
                       w * (uint32_t)(UI_SHADE_TAB_HIGH + 2 * UI_SHADE_TAB_FADE) == h * (uint32_t)UI_SHADE_TAB_NARROW,
                   "a narrow picture is as wide as its steel");
    }
    const float cell = (float)w / (float)UI_SHADE_TAB_NARROW;
    const uint32_t middle = (uint32_t)((MIDDLE + 0.1f + (float)UI_SHADE_TAB_FADE) * cell), high = (uint32_t)((3.1f + (float)UI_SHADE_TAB_FADE) * cell);
    const uint8_t *arrow = made[0] + 4 * (size_t)(middle * w + (uint32_t)(5.6f * cell));
    const uint8_t *steel = made[0] + 4 * (size_t)(high * w + (uint32_t)(5.6f * cell));
    const uint8_t *edge = made[0] + 4 * (size_t)(middle * w + w - 2);
    const uint8_t *bright = made[2] + 4 * (size_t)(middle * w + (uint32_t)(5.6f * cell));
    Test_Check(steel[3] == 255 && abs(steel[0] - steel[2]) < 10 && steel[0] > 50 && steel[0] < 110, "it is grey steel");
    Test_Check(arrow[3] == 255 && arrow[0] > 2 * arrow[2] && bright[3] == 255 && bright[0] > arrow[0] + 60, "with an arrow that lights up");
    Test_Check(edge[3] >= 220 && abs(edge[0] - edge[2]) < 20, "and steel up to the grid");
    bool mirrored = true;
    for (uint32_t i = 0; i < w * h; i++) {
        const size_t turned = 4 * (size_t)(i / w * w + w - 1 - i % w);
        mirrored = mirrored && memcmp(made[0] + 4 * (size_t)i, made[1] + turned, 4) == 0 && memcmp(made[2] + 4 * (size_t)i, made[3] + turned, 4) == 0;
    }
    Test_Check(mirrored, "the right one is the left one turned around");
    for (int i = 0; i < 4; i++)
        free(made[i]);
}

/** The tile of a portrait has the size, the cut corners and the quiet warm grey of the backgrounds of the cartridge, with a grain. */
static void check_portrait_tile(void) {
    uint8_t *tile = nullptr, *again = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_PORTRAIT, &tile, &w, &h) == MOTECH_OK && w == 27 && h == 30, "the tile is as large as a portrait");
    Test_Check(UI_ShadeCompose(UI_SHADE_PORTRAIT, &again, &w, &h) == MOTECH_OK && memcmp(tile, again, (size_t)w * h * 4) == 0,
               "and the same on every run");
    int clear = 0, darkest = 255, lightest = 0;
    long sum = 0;
    for (uint32_t i = 0; i < w * h; i++) {
        const uint8_t *texel = tile + 4 * (size_t)i;
        if (texel[3] == 0) {
            clear++;
            continue;
        }
        Test_Check(texel[3] == 255 && texel[0] >= texel[1] && texel[1] >= texel[2] && texel[0] - texel[2] < 8, "a solid grey, a little warm");
        darkest = texel[1] < darkest ? texel[1] : darkest;
        lightest = texel[1] > lightest ? texel[1] : lightest;
        sum += texel[1];
    }
    const uint32_t solid = w * h - (uint32_t)clear;
    Test_Check(solid > 0, "the tile is not empty");
    const long mean = sum / (long)solid;
    Test_Check(clear == 4 * 3 && tile[3] == 0 && tile[4 * 2 + 3] == 255 && tile[4 * (size_t)(w * h - 1) + 3] == 0, "three texels are cut off each corner");
    Test_Check(mean > 36 && mean < 52 && lightest - darkest > 16 && lightest < 72, "it is as dark as the stone of the cartridge and mottled");
    free(tile);
    free(again);
}

/** The glow is whole in the middle, clears evenly to every edge with no line in it, and its clear texels are yellow for the filter. */
static void check_glow(void) {
    uint8_t *made = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_GLOW, &made, &w, &h) == MOTECH_OK && w == (uint32_t)UI_SHADE_GLOW_SIDE && h == w, "the glow is a square");
    const uint32_t middle = h / 2 * w;
    for (uint32_t i = 0; i < w * h; i++) {
        const uint32_t x = i % w, y = i / w;
        const uint8_t *texel = made + 4 * (size_t)i;
        Test_Check(texel[0] == 255 && texel[1] == 176 && texel[2] == 48, "every texel is the yellow of a lit arrow");
        Test_Check(texel[3] == made[4 * (size_t)(y * w + w - 1 - x) + 3] && texel[3] == made[4 * (size_t)(x * w + y) + 3], "all sides are alike");
        Test_Check((x != 0 && y != 0) || texel[3] == 0, "the edge is clear");
    }
    for (uint32_t x = 1; x <= w / 2; x++) {
        const int step = made[4 * (size_t)(middle + x) + 3] - made[4 * (size_t)(middle + x - 1) + 3];
        Test_Check(step >= 0 && step <= 20, "it grows to the middle in small steps");
    }
    Test_Check(made[4 * (size_t)(middle + w / 2) + 3] > 140 && made[4 * (size_t)(middle + w / 2) + 3] < 180, "where what lies behind it still shows");
    free(made);
}

/** The round glow is whole up to the edge of what lies over it, clears from there to its own edge and is the same all round: two texels as far
 * from the middle are as light, so it has no side and no corner. */
static void check_round_glow(void) {
    uint8_t *made = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_GLOW_ROUND, &made, &w, &h) == MOTECH_OK && w == (uint32_t)UI_SHADE_ROUND_SIDE && h == w, "the round glow is a square picture");
    const float half = 0.5f * (float)w;
    for (uint32_t i = 0; i < w * h; i++) {
        const uint8_t *texel = made + 4 * (size_t)i;
        const float way = hypotf((float)(i % w) + 0.5f - half, (float)(i / w) + 0.5f - half) / half;
        Test_Check(texel[0] == 255 && texel[1] == 176 && texel[2] == 48, "every texel is the yellow of a lit arrow");
        Test_Check(way < 1.0f || texel[3] == 0, "its corners are clear");
        Test_Check(way > UI_SHADE_ROUND_WHOLE || (texel[3] > 150 && texel[3] < 165), "it is whole under the picture");
        for (uint32_t other = i; other < w * h; other += 97) {
            const float next = hypotf((float)(other % w) + 0.5f - half, (float)(other / w) + 0.5f - half) / half;
            Test_Check(way <= next ? texel[3] >= made[4 * (size_t)other + 3] : texel[3] <= made[4 * (size_t)other + 3], "and goes by the way from the middle alone");
        }
    }
    free(made);
}

/** The fog is black and clear round its middle, and it thickens on every side to where it is whole. */
static void check_fog(void) {
    uint8_t *made = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_FOG, &made, &w, &h) == MOTECH_OK && w == (uint32_t)UI_SHADE_FOG_SIDE && h == w, "the fog is a square picture");
    const float half = 0.5f * (float)w, cells = UI_SHADE_FOG_REACH / half;
    for (uint32_t i = 0; i < w * h; i++) {
        const uint8_t *texel = made + 4 * (size_t)i;
        const float out = cells * hypotf((float)(i % w) + 0.5f - half, (float)(i / w) + 0.5f - half);
        Test_Check(texel[0] == 0 && texel[1] == 0 && texel[2] == 0, "it is black");
        Test_Check(out > UI_SHADE_FOG_CLEAR || texel[3] == 0, "it is clear where the climb is");
        Test_Check(out < UI_SHADE_FOG_WHOLE || (texel[3] > 230 && texel[3] < 245), "and all but black far from there");
        Test_Check(i % w < w / 2 || i % w + 1 == w || texel[7] >= texel[3], "it thickens on the way out");
    }
    free(made);
}

/** The dot is white and round, whole in its middle and clear in its corners and along its edge. */
static void check_dot(void) {
    uint8_t *made = nullptr;
    uint32_t w = 0, h = 0;
    Test_Check(UI_ShadeCompose(UI_SHADE_DOT, &made, &w, &h) == MOTECH_OK && w == (uint32_t)UI_SHADE_DOT_SIDE && h == w, "the dot is a square picture");
    for (uint32_t i = 0; i < w * h; i++) {
        const uint8_t *texel = made + 4 * (size_t)i;
        const uint32_t x = i % w, y = i / w;
        Test_Check(texel[0] == 255 && texel[1] == 255 && texel[2] == 255, "every texel is white");
        Test_Check((x != 0 && y != 0) || texel[3] == 0, "its edge is clear");
        Test_Check(texel[3] == made[4 * (size_t)(x * w + y) + 3], "and it is round");
    }
    Test_Check(made[4 * (size_t)(w / 2 * w + w / 2) + 3] == 255, "its middle is solid");
    free(made);
}

/**
 * Runs the checks of the shades.
 * @return 0 when every check passed.
 */
int main(void) {
    check_veil_curve();
    check_pictures();
    check_tab();
    check_narrow_tab();
    check_lights_are_crisp();
    check_portrait_tile();
    check_glow();
    check_round_glow();
    check_fog();
    check_dot();
    return 0;
}
