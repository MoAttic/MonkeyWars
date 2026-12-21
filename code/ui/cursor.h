/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CURSOR_H
#define CURSOR_H

#include "design.h"
#include <string.h>

/* The cursor is a small grid of texels. Each texel becomes scale by scale screen pixels, so the stepped edges stay
 * sharp at every output size. HOT_COL and HOT_ROW name the texel whose top middle pixel is the hot spot. */
enum { CURSOR_COLS = 13, CURSOR_ROWS = 20, CURSOR_HOT_COL = 0, CURSOR_HOT_ROW = 0 };
enum { CURSOR_MAX_SCALE = 8 };

/* A pointer in the menu's gold: tip at the top left, a straight left edge, a slanted right edge and a tail that
 * leans right. The bevel is lit from the top left like the menu type, on the dark outline the menu letters carry. */
static const char cursor_art[CURSOR_ROWS][CURSOR_COLS + 1] = {
    "#            ",
    "##           ",
    "#H#          ",
    "#HB#         ",
    "#HLB#        ",
    "#HLGB#       ",
    "#HLGGB#      ",
    "#HLGGGB#     ",
    "#HLGGGGB#    ",
    "#HLGGGGGB#   ",
    "#HLGGGGGGB#  ",
    "#HLGGGGGGGB# ",
    "#HLGGGGB#####",
    "#HLB#LGB#    ",
    "#HB# #LGB#   ",
    "#B#  #LGB#   ",
    "##    #LGB#  ",
    "#     #LGB#  ",
    "       #LGB# ",
    "        ###  ",
};

static const struct { char symbol; unsigned char rgba[4]; } n64c_cursor_palette[] = {
    {'#', { 29,  17,   9, 255}},
    {'H', {255, 246, 181, 255}},
    {'L', {255, 212,  85, 255}},
    {'G', {232, 166,  44, 255}},
    {'B', {181,  99,  24, 255}},
    {'S', {101,  51,  14, 255}},
};

/* Two screen pixels per texel at 720 lines, three at 1080, four at 1440. */
static inline int cursor_scale(int window_height)
{
    int scale = window_height > 0 ? (window_height + DESIGN_CURSOR_LINES_PER_STEP / 2) / DESIGN_CURSOR_LINES_PER_STEP : 2;
    if (scale < 2) scale = 2;
    if (scale > CURSOR_MAX_SCALE) scale = CURSOR_MAX_SCALE;
    return scale;
}

static inline int cursor_width(int scale) { return CURSOR_COLS * scale; }
static inline int cursor_height(int scale) { return CURSOR_ROWS * scale; }
static inline int cursor_hot_x(int scale) { return CURSOR_HOT_COL * scale + scale / 2; }
static inline int cursor_hot_y(int scale) { return CURSOR_HOT_ROW * scale; }

/* Fills rgba with width by height pixels, rows tightly packed. Unlisted symbols stay transparent. */
static inline void cursor_render(unsigned char *rgba, int scale)
{
    const int width = cursor_width(scale), height = cursor_height(scale);
    memset(rgba, 0, (size_t)width * (size_t)height * 4);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const char symbol = cursor_art[y / scale][x / scale];
            for (size_t i = 0; i < sizeof n64c_cursor_palette / sizeof n64c_cursor_palette[0]; ++i)
                if (symbol == n64c_cursor_palette[i].symbol) {
                    memcpy(rgba + ((size_t)y * (size_t)width + (size_t)x) * 4, n64c_cursor_palette[i].rgba, 4);
                    break;
                }
        }
}

#endif
