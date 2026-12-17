/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_CURSOR_H
#define N64C_CURSOR_H

#include <string.h>

/* The cursor is a small grid of texels. Each texel becomes scale by scale screen pixels, so the stepped edges stay
 * sharp at every output size. HOT_COL and HOT_ROW name the texel whose top middle pixel is the hot spot. */
#if RAGE_NATIVE_SETTINGS
enum { N64C_CURSOR_COLS = 13, N64C_CURSOR_ROWS = 20, N64C_CURSOR_HOT_COL = 0, N64C_CURSOR_HOT_ROW = 0 };
enum { N64C_CURSOR_MAX_SCALE = 8 };

/* A pointer in the menu's gold: tip at the top left, a straight left edge, a slanted right edge and a tail that
 * leans right. The bevel is lit from the top left like the menu type, on the dark outline the menu letters carry. */
static const char n64c_cursor_art[N64C_CURSOR_ROWS][N64C_CURSOR_COLS + 1] = {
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
static inline int n64c_cursor_scale(int window_height)
{
    int scale = window_height > 0 ? (window_height + 180) / 360 : 2;
    if (scale < 2) scale = 2;
    if (scale > N64C_CURSOR_MAX_SCALE) scale = N64C_CURSOR_MAX_SCALE;
    return scale;
}
#else
enum { N64C_CURSOR_COLS = 32, N64C_CURSOR_ROWS = 32, N64C_CURSOR_HOT_COL = 1, N64C_CURSOR_HOT_ROW = 1 };
enum { N64C_CURSOR_MAX_SCALE = 1 };

/* Top-left light on a bronze arrow. Spaces and unused pixels are transparent. */
static const char n64c_cursor_art[N64C_CURSOR_ROWS][N64C_CURSOR_COLS + 1] = {
    "",
    " #",
    " ##",
    " #H#",
    " #HL#",
    " #HGL#",
    " #HGGL#",
    " #HLGGL#",
    " #HLGGGL#",
    " #HLGGBGL#",
    " #HLGGGBGL#",
    " #HLGGBBBGL#",
    " #HLGGBBBBGL#",
    " #HLGBBBBBBGL#",
    " #HLGBBSSBBBSL#",
    " #HLGBSSBBBBBSS#",
    " #HLGBS##########",
    " #HLB##GLBS#",
    " #HL##LGBBSS#",
    " #H# #LLGBBS#",
    " ##   #LGBBSS#",
    " #    #LLGBBS#",
    "       #LGBBSS#",
    "       #LLGBSS#",
    "        #LBSS#",
    "        #####",
};

static const struct { char symbol; unsigned char rgba[4]; } n64c_cursor_palette[] = {
    {'#', { 28, 15, 12, 255}},
    {'H', {255, 236, 167, 255}},
    {'L', {255, 194,  90, 255}},
    {'G', {221, 141,  48, 255}},
    {'B', {151,  75,  29, 255}},
    {'S', { 91,  43,  21, 255}},
};

static inline int n64c_cursor_scale(int window_height)
{
    (void)window_height;
    return 1;
}
#endif

static inline int n64c_cursor_width(int scale) { return N64C_CURSOR_COLS * scale; }
static inline int n64c_cursor_height(int scale) { return N64C_CURSOR_ROWS * scale; }
static inline int n64c_cursor_hot_x(int scale) { return N64C_CURSOR_HOT_COL * scale + scale / 2; }
static inline int n64c_cursor_hot_y(int scale) { return N64C_CURSOR_HOT_ROW * scale; }

/* Fills rgba with width by height pixels, rows tightly packed. Unlisted symbols stay transparent. */
static inline void n64c_cursor_render(unsigned char *rgba, int scale)
{
    const int width = n64c_cursor_width(scale), height = n64c_cursor_height(scale);
    memset(rgba, 0, (size_t)width * (size_t)height * 4);
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x) {
            const char symbol = n64c_cursor_art[y / scale][x / scale];
            for (size_t i = 0; i < sizeof n64c_cursor_palette / sizeof n64c_cursor_palette[0]; ++i)
                if (symbol == n64c_cursor_palette[i].symbol) {
                    memcpy(rgba + ((size_t)y * (size_t)width + (size_t)x) * 4, n64c_cursor_palette[i].rgba, 4);
                    break;
                }
        }
}

#endif
