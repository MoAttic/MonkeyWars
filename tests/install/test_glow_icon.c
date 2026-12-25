/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The installer M's floating glow: the dark shadow halo lifts, a soft translucent luminous halo
 * surrounds the opaque core, and the Shimmy descriptor carries the styled PNG as both brand icons.
 * An optional argument names the PNG the glow_icon host tool wrote for the Android installer: it
 * must hold the same pixels the native installer styles at run time. */
#include "../test_check.h"
#include "packaging/native/inst_icon.h"
#include "packaging/native/inst_shimmy.h"
#include "shimmy/render.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SRC = 64, CORE_X = 16, CORE_Y = 12, CORE_W = 24, CORE_H = 32, SHADOW = 5, OUT = 128 };

static uint8_t *px(uint8_t *rgba, int w, int x, int y) {
    return rgba + ((size_t)y * (size_t)w + (size_t)x) * 4u;
}

static void put(uint8_t *p, const uint8_t colour[4]) {
    memcpy(p, colour, 4);
}

static int max3(const uint8_t *p) {
    int m = p[0] > p[1] ? p[0] : p[1];
    return m > p[2] ? m : p[2];
}

/* A red to orange block with a black outline and a navy translucent drop shadow below and to the
 * right, as the shipped M draws it. */
static uint8_t *synthetic_icon(void) {
    uint8_t *rgba = calloc((size_t)SRC * SRC, 4u);
    Test_Check(rgba != NULL, "synthetic icon allocates");
    for (int y = CORE_Y + SHADOW; y < CORE_Y + CORE_H + SHADOW; ++y)
        for (int x = CORE_X + SHADOW; x < CORE_X + CORE_W + SHADOW; ++x)
            put(px(rgba, SRC, x, y), (const uint8_t[4]){0, 0, 14, 150});
    for (int y = CORE_Y; y < CORE_Y + CORE_H; ++y)
        for (int x = CORE_X; x < CORE_X + CORE_W; ++x) {
            const bool border =
                x == CORE_X || y == CORE_Y || x == CORE_X + CORE_W - 1 || y == CORE_Y + CORE_H - 1;
            if (border)
                put(px(rgba, SRC, x, y), (const uint8_t[4]){13, 13, 13, 255});
            else
                put(px(rgba, SRC, x, y), (const uint8_t[4]){(uint8_t)(180 + (y - CORE_Y) * 2),
                                                            (uint8_t)(20 + (y - CORE_Y) * 2), 20, 255});
        }
    return rgba;
}

static void lift_shadow(void) {
    uint8_t *rgba = synthetic_icon();
    inst_icon_lift_shadow(rgba, SRC, SRC);
    const uint8_t *far = px(rgba, SRC, CORE_X + CORE_W + SHADOW - 1, CORE_Y + CORE_H + SHADOW - 1);
    Test_Check(far[3] == 0, "shadow away from the core lifts");
    const uint8_t *ring = px(rgba, SRC, CORE_X + CORE_W, CORE_Y + CORE_H);
    Test_Check(ring[3] == 150, "shadow pixel at the core edge stays as anti-aliasing");
    for (int y = CORE_Y; y < CORE_Y + CORE_H; ++y)
        for (int x = CORE_X; x < CORE_X + CORE_W; ++x)
            Test_Check(px(rgba, SRC, x, y)[3] == 255, "lifting keeps every opaque pixel");
    free(rgba);
}

static void glow_color(void) {
    uint8_t *rgba = synthetic_icon();
    const uint32_t c = inst_icon_glow_color(rgba, SRC, SRC);
    const int r = (int)(c >> 16U), g = (int)((c >> 8U) & 0xFFU), b = (int)(c & 0xFFU);
    Test_Check(r == 255 && g > b && g < 200, "red to orange palette glows a luminous warm orange");
    uint8_t grey[4 * 4 * 4];
    for (size_t i = 0; i < sizeof grey; i += 4)
        put(grey + i, (const uint8_t[4]){128, 128, 128, 255});
    Test_Check(inst_icon_glow_color(grey, 4, 4) == 0xF8FAFCu, "a grey icon glows soft white");
    free(rgba);
}

static void glow_halo(void) {
    uint8_t *src = synthetic_icon();
    uint8_t *out = inst_icon_glow_rgba(src, SRC, SRC, OUT);
    Test_Check(out != NULL, "synthetic icon styles");
    Test_Check(inst_icon_glow_rgba(src, SRC, SRC, 8) == NULL, "a tiny square is refused");
    Test_Check(px(out, OUT, 0, 0)[3] == 0 && px(out, OUT, OUT - 1, OUT - 1)[3] == 0,
               "corners stay transparent: the halo fits inside the square");

    /* The core is fitted centred: find its opaque extent and check its colour holds. */
    int x0 = OUT, x1 = -1, y0 = OUT, y1 = -1, opaque = 0;
    for (int y = 0; y < OUT; ++y)
        for (int x = 0; x < OUT; ++x)
            if (px(out, OUT, x, y)[3] == 255) {
                ++opaque;
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
            }
    Test_Check(opaque > 0 && x1 > x0 && y1 > y0, "opaque core survives the glow");
    Test_Check(opaque == (x1 - x0 + 1) * (y1 - y0 + 1),
               "opaque core stays one solid block, no holes");
    const int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    const uint8_t *mid = px(out, OUT, cx, cy);
    const int sy = CORE_Y + (cy - y0) * CORE_H / (y1 - y0 + 1);
    const uint8_t *want = px(src, SRC, CORE_X + CORE_W / 2, sy);
    Test_Check(abs(mid[0] - want[0]) <= 2 && abs(mid[1] - want[1]) <= 2 && mid[2] == want[2],
               "opaque core keeps its colour");
    Test_Check(max3(px(out, OUT, x0, cy)) < 40, "black outline stays crisp at the core edge");

    /* Outward from the left edge, away from the old shadow, the halo is luminous, translucent,
     * and fades. */
    int prev = 256, halo = 0;
    for (int x = x0 - 1; x >= 0; --x) {
        const uint8_t *p = px(out, OUT, x, cy);
        if (!p[3])
            break;
        Test_Check(p[3] < 255, "halo is translucent");
        Test_Check(p[0] == 255 && max3(p) >= 200, "halo is luminous, never a dark shadow");
        Test_Check(p[3] <= prev, "halo fades outward");
        prev = p[3];
        ++halo;
    }
    Test_Check(halo >= OUT / 32, "halo reaches out from the core");
    Test_Check(prev < 64, "halo fades to almost nothing before the square's edge");

    /* Nothing dark and translucent remains anywhere: the drop shadow is gone. */
    int dark = 0, luminous = 0;
    for (int y = 0; y < OUT; ++y)
        for (int x = 0; x < OUT; ++x) {
            const uint8_t *p = px(out, OUT, x, y);
            if (p[3] > 0 && p[3] < 255) {
                dark += max3(p) < 80;
                luminous += max3(p) >= 200;
            }
        }
    Test_Check(dark == 0, "no dark translucent shadow pixel remains");
    Test_Check(luminous > 4 * (x1 - x0 + y1 - y0), "halo surrounds the whole core");
    free(out);
    free(src);
}

/* The shipped M through the descriptor every Shimmy dialog and the window icons read. */
static void descriptor_icons(const char *tool_png) {
    const ShimmyGameDescriptor *desc = inst_shimmy_game();
    Test_Check(desc->installer_icon_png && desc->installer_icon_png_size > 8,
               "descriptor carries an installer icon");
    Test_Check(desc->game_icon_png && desc->game_icon_png_size > 8,
               "descriptor carries a game icon");
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    Test_Check(!memcmp(desc->installer_icon_png, sig, 8) && !memcmp(desc->game_icon_png, sig, 8),
               "both icons are PNG");
    size_t again = 0;
    Test_Check(inst_shimmy_icon_png(&again) == desc->installer_icon_png &&
                   again == desc->installer_icon_png_size,
               "the styled PNG is encoded once and shared");

    uint8_t *rgba = NULL;
    int w = 0, h = 0;
    Test_Check(
        shimmy_png_decode(desc->installer_icon_png, desc->installer_icon_png_size, &rgba, &w, &h),
        "Shimmy decodes the installer icon");
    Test_Check(w == INST_SHIMMY_ICON_SIZE && h == INST_SHIMMY_ICON_SIZE,
               "installer icon is the styled square");
    uint8_t *game = NULL;
    int gw = 0, gh = 0;
    Test_Check(shimmy_png_decode(desc->game_icon_png, desc->game_icon_png_size, &game, &gw, &gh) &&
                   gw == w && gh == h,
               "Shimmy decodes the game icon");
    free(game);
    int size = 0;
    const uint8_t *styled = inst_shimmy_icon_rgba(&size);
    Test_Check(styled && size == w && !memcmp(styled, rgba, (size_t)w * (size_t)h * 4u),
               "PNG round-trips the styled pixels exactly");

    int opaque = 0, halo = 0, dark = 0;
    for (int i = 0; i < w * h; ++i) {
        const uint8_t *p = rgba + (size_t)i * 4u;
        opaque += p[3] == 255;
        if (p[3] > 0 && p[3] < 255)
            halo += max3(p) >= 200;
        /* The shadow was dark at alpha 69 to 242. The black outline's own downscaled edge stays
         * nearly opaque, above 224. */
        if (p[3] > 0 && p[3] < 224)
            dark += max3(p) < 64;
    }
    printf("glow icon: %d opaque, %d luminous halo, %d dark translucent of %d\n", opaque, halo,
           dark, w * h);
    Test_Check(opaque > w * h / 4, "the M core stays opaque");
    Test_Check(halo > w * h / 16, "a luminous halo surrounds the M");
    Test_Check(dark == 0, "the dark drop shadow is lifted");
    Test_Check(rgba[3] == 0 && rgba[((size_t)w * (size_t)h - 1u) * 4u + 3u] == 0,
               "corners stay transparent");

    uint8_t header[48 * 48 * 4];
    Test_Check(shimmy_brand_icon_rgba(desc, true, 48, header), "sidebar icon scales to 48 px");
    free(rgba);

    if (tool_png) {
        FILE *f = fopen(tool_png, "rb");
        Test_Check(f != NULL, "host tool PNG opens");
        Test_Check(!fseek(f, 0, SEEK_END), "host tool PNG seeks to its end");
        const long len = ftell(f);
        Test_Check(!fseek(f, 0, SEEK_SET), "host tool PNG rewinds");
        Test_Check(len > 8, "host tool PNG has bytes");
        uint8_t *bytes = malloc((size_t)len);
        Test_Check(bytes && fread(bytes, 1, (size_t)len, f) == (size_t)len, "host tool PNG reads");
        Test_Check(!fclose(f), "host tool PNG closes");
        uint8_t *tool = NULL;
        int tw = 0, th = 0;
        Test_Check(shimmy_png_decode(bytes, (size_t)len, &tool, &tw, &th) && tw == size &&
                       th == size,
                   "host tool PNG decodes at the styled size");
        Test_Check(!memcmp(tool, styled, (size_t)size * (size_t)size * 4u),
                   "Android asset holds the same glowing M as the native installer");
        free(tool);
        free(bytes);
    }
}

int main(int argc, char **argv) {
    lift_shadow();
    glow_color();
    glow_halo();
    descriptor_icons(argc > 1 ? argv[1] : NULL);
    puts("glow icon: ok");
    return 0;
}
