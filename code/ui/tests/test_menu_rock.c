/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The healing of the menu rock: the step across the patch, the grain, the tone and the cubic enlargement. */
#include "menu_rock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"

enum { ROCK_W = 60, ROCK_H = 40, STONE = 90, PATCH = 60 };

/**
 * Fills a picture with one grey.
 * @param rgba the picture
 * @param texels its texels
 * @param grey the grey
 */
static void fill(uint8_t *rgba, size_t texels, uint8_t grey)
{
    for (size_t i = 0; i < texels; ++i) {
        memset(rgba + 4 * i, grey, 3);
        rgba[4 * i + 3] = 255;
    }
}

/**
 * Reads the red of a texel of the stone.
 * @param rgba the stone
 * @param x the column
 * @param y the row
 * @return the red
 */
static int red(const uint8_t *rgba, int x, int y)
{
    return rgba[4 * ((size_t)y * ROCK_W + (size_t)x)];
}

/**
 * Checks that a patch darker than the stone has no edge left, that the stone away from it stands and that a fracture that
 * crosses the edge is still there.
 */
static void check_seam(void)
{
    enum { FRACTURE = 30, STEP = STONE - PATCH, SOFT = 6 };
    static uint8_t rock[ROCK_W * ROCK_H * 4];
    const MenuRockPatch patch = {20, 15, 45, ROCK_H};
    fill(rock, (size_t)ROCK_W * ROCK_H, STONE);
    for (int y = patch.y0; y < patch.y1; ++y)
        fill(rock + 4 * ((size_t)y * ROCK_W + (size_t)patch.x0), (size_t)(patch.x1 - patch.x0), PATCH);
    for (int y = 0; y < ROCK_H; ++y)
        fill(rock + 4 * ((size_t)y * ROCK_W + FRACTURE), 1, 10);
    Test_Check(menu_rock_seam(rock, ROCK_W, ROCK_H, patch) == MOTECH_OK, "a patch inside the stone heals");
    int widest = 0;
    for (int x = 10; x < 55; ++x)
        widest = abs(red(rock, x, 30) - red(rock, x - 1, 30)) > widest && x != FRACTURE && x != FRACTURE + 1
                     ? abs(red(rock, x, 30) - red(rock, x - 1, 30)) : widest;
    for (int y = 5; y < ROCK_H; ++y)
        widest = abs(red(rock, 25, y) - red(rock, 25, y - 1)) > widest ? abs(red(rock, 25, y) - red(rock, 25, y - 1)) : widest;
    Test_Check(widest > 0 && widest <= SOFT && widest < STEP, "no edge of the patch is a step any more");
    Test_Check(red(rock, 2, 2) == STONE && red(rock, 57, 35) == STONE && red(rock, 38, 30) == PATCH,
               "the stone and the patch away from the seam stand");
    Test_Check(red(rock, FRACTURE, 15) < red(rock, FRACTURE + 2, 15) - 30, "a fracture crosses the seam");
    const MenuRockPatch bad[] = {{-1, 0, 5, 5}, {0, 0, ROCK_W + 1, 5}, {5, 5, 5, 9}, {5, 9, 9, 9}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(menu_rock_seam(rock, ROCK_W, ROCK_H, bad[i]) == MOTECH_ERR_INVALID, "a patch outside the stone is refused");
    Test_Check(menu_rock_seam(nullptr, ROCK_W, ROCK_H, patch) == MOTECH_ERR_INVALID, "no stone is refused");
    const MenuRockPatch whole = {0, 0, ROCK_W, ROCK_H};
    fill(rock, (size_t)ROCK_W * ROCK_H, STONE);
    Test_Check(menu_rock_seam(rock, ROCK_W, ROCK_H, whole) == MOTECH_OK && red(rock, 0, 0) == STONE,
               "a patch that is the whole stone has no seam");
}

/**
 * Checks that dotted grain goes, that a fracture stays sharp and that the alpha is left alone.
 */
static void check_smooth(void)
{
    static uint8_t rock[ROCK_W * ROCK_H * 4];
    fill(rock, (size_t)ROCK_W * ROCK_H, STONE);
    for (int y = 0; y < ROCK_H; ++y)
        for (int x = 0; x < ROCK_W; ++x)
            if ((x + y) % 2 == 0)
                memset(rock + 4 * ((size_t)y * ROCK_W + (size_t)x), STONE + 12, 3);
    for (int y = 0; y < ROCK_H; ++y)
        for (int x = 40; x < 43; ++x)
            memset(rock + 4 * ((size_t)y * ROCK_W + (size_t)x), 5, 3);
    rock[3] = 77;
    Test_Check(menu_rock_smooth(rock, ROCK_W, ROCK_H) == MOTECH_OK, "a stone smooths");
    Test_Check(abs(red(rock, 20, 20) - red(rock, 21, 20)) <= 3, "the dots of the grain are one tone");
    Test_Check(red(rock, 41, 20) == 5 && red(rock, 39, 20) > STONE - 2 && red(rock, 40, 20) < 8, "a fracture keeps its edge");
    Test_Check(rock[3] == 77 && rock[7] == 255, "the alpha stands");
    uint8_t one[4] = {9, 8, 7, 6};
    Test_Check(menu_rock_smooth(one, 1, 1) == MOTECH_OK && one[0] == 9 && one[1] == 8 && one[2] == 7 && one[3] == 6,
               "a stone of one texel stands");
    Test_Check(menu_rock_smooth(nullptr, 4, 4) == MOTECH_ERR_INVALID && menu_rock_smooth(one, 0, 1) == MOTECH_ERR_INVALID,
               "no stone is refused");
}

/**
 * Checks that the healing keeps the tone and the hue of a stone, down to its darkest cracks.
 */
static void check_tone(void)
{
    static const uint8_t tones[][3] = {{0, 0, 0}, {13, 11, 8}, {63, 55, 42}, {108, 96, 70}};
    static uint8_t rock[ROCK_W * ROCK_H * 4];
    for (size_t t = 0; t < sizeof tones / sizeof tones[0]; ++t) {
        fill(rock, (size_t)ROCK_W * ROCK_H, 0);
        for (size_t i = 0; i < (size_t)ROCK_W * ROCK_H; ++i)
            memcpy(rock + 4 * i, tones[t], 3);
        Test_Check(menu_rock_smooth(rock, ROCK_W, ROCK_H) == MOTECH_OK, "a coloured stone smooths");
        uint8_t *large = menu_rock_enlarge(rock, ROCK_W, ROCK_H, MENU_ROCK_ZOOM);
        Test_Check(large != nullptr, "a coloured stone enlarges");
        bool same = true;
        for (size_t i = 0; i < (size_t)ROCK_W * ROCK_H * MENU_ROCK_ZOOM * MENU_ROCK_ZOOM; ++i)
            same = same && memcmp(large + 4 * i, tones[t], 3) == 0;
        Test_Check(same, "the healed stone has the colour of the cartridge");
        free(large);
    }
}

/**
 * Checks the enlargement: a flat stone stays flat to its last texel, a slope stays a slope with no block in it, and a stone
 * that is large already is not enlarged.
 */
static void check_enlarge(void)
{
    enum { SLOPE_FIRST = 3 * MENU_ROCK_ZOOM, SLOPE_END = (ROCK_W - 3) * MENU_ROCK_ZOOM };
    static uint8_t rock[ROCK_W * ROCK_H * 4];
    fill(rock, (size_t)ROCK_W * ROCK_H, STONE);
    uint8_t *flat = menu_rock_enlarge(rock, ROCK_W, ROCK_H, MENU_ROCK_ZOOM);
    Test_Check(flat != nullptr, "a stone enlarges");
    const size_t texels = (size_t)ROCK_W * ROCK_H * MENU_ROCK_ZOOM * MENU_ROCK_ZOOM;
    bool even = true;
    for (size_t i = 0; i < texels; ++i)
        even = even && flat[4 * i] == STONE && flat[4 * i + 2] == STONE && flat[4 * i + 3] == 255;
    Test_Check(even, "a flat stone stays flat and opaque to its last texel");
    free(flat);
    for (int x = 0; x < ROCK_W; ++x)
        for (int y = 0; y < ROCK_H; ++y)
            memset(rock + 4 * ((size_t)y * ROCK_W + (size_t)x), 4 * x, 3);
    uint8_t *slope = menu_rock_enlarge(rock, ROCK_W, ROCK_H, MENU_ROCK_ZOOM);
    Test_Check(slope != nullptr, "a slope enlarges");
    bool smooth = true;
    for (size_t x = SLOPE_FIRST; x < SLOPE_END; ++x)
        smooth = smooth && slope[4 * x] - slope[4 * (x - 1)] == 1;
    Test_Check(smooth, "a slope of four a texel climbs by one a step");
    free(slope);
    uint8_t *same = menu_rock_enlarge(rock, ROCK_W, ROCK_H, 1);
    Test_Check(same && memcmp(same, rock, sizeof rock) == 0, "an enlargement of one is the picture");
    free(same);
    Test_Check(!menu_rock_enlarge(nullptr, 4, 4, 2) && !menu_rock_enlarge(rock, 0, 4, 2) && !menu_rock_enlarge(rock, 4, 4, 0) &&
                   !menu_rock_enlarge(rock, 4, 4, MENU_ROCK_ZOOM + 1),
               "a bad enlargement is refused");
    Test_Check(menu_rock_zoom(284, 183) == MENU_ROCK_ZOOM && menu_rock_zoom(1337, 777) == 1 && menu_rock_zoom(419, 1999) == 1,
               "only the small stone of the archive is enlarged");
}

/**
 * Runs the checks of the menu rock.
 * @return 0 when every check passes
 */
int main(void)
{
    check_seam();
    check_smooth();
    check_tone();
    check_enlarge();
    return 0;
}
