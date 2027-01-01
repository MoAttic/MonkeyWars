/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_console_steel.c
 * @brief The steel of a console: pieces that cover the picture once with nothing in the openings, the pages that never change, the seal
 *        around the openings, and pixels that are whole steel up to the edge of a bay and none past it.
 */
#include <math.h>
#include <string.h>

#include "../mwui_theme.h"
#include "../screens/console_page.h"
#include "../screens/console_steel.h"
#include "steel_edge.h"
#include "test_check.h"

/** The shapes: 4:3, 16:10, 16:9 up to 4K, 32:9, portrait and odd ones. */
static const float k_windows[][2] = {{640, 480},   {1440, 1080}, {1920, 1200}, {1920, 1080}, {3840, 2160},
                                     {3840, 1080}, {1080, 1920}, {419, 1999},  {1337, 777}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], BOXES = 32 };

static SteelPictures s_pictures;

/** Counts the pieces that lie over the middle of a cell. */
static int pieces_at(const MwuiNode *nodes, int count, float x, float y) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        const MwuiCells at = nodes[i].cells;
        found += x > at.x && x < at.x + at.w && y > at.y && y < at.y + at.h;
    }
    return found;
}

/** Every texel of the picture is drawn once at its own place, but for those of the openings, whatever the bays take. */
static void check_cover(void) {
    for (int i = 0; i < 2 * CONSOLE_SIDES; i++) {
        const ConsoleSide side = (ConsoleSide)(i % CONSOLE_SIDES);
        const bool right = side == CONSOLE_SIDE_RIGHT, gives = i >= CONSOLE_SIDES;
        const float origin = right ? 182.0f : 2.0f;
        MwuiNode nodes[CONSOLE_STEEL_NODES];
        const int count = ConsoleSteel_Build(side, right ? 232.0f : 52.0f, gives ? 1.0f : 0.0f, nodes);
        Test_Check(count == (gives ? CONSOLE_STEEL_NODES : CONSOLE_STEEL_STILL_NODES), "a console is a few pieces");
        for (int n = 0; n < count; n++) {
            Test_Check(nodes[n].part.x == nodes[n].cells.x - origin && nodes[n].part.y == nodes[n].cells.y - 2.0f &&
                           nodes[n].part.w == nodes[n].cells.w && nodes[n].part.h == nodes[n].cells.h,
                       "a piece shows its own part of the picture");
            Test_Check(nodes[n].hold == (right ? MWUI_HOLD_RIGHT : MWUI_HOLD_LEFT), "and slides with its door");
        }
        for (int at = 0; at < STEEL_EDGE_WIDE * STEEL_EDGE_HIGH; at++) {
            const int x = at % STEEL_EDGE_WIDE, y = at / STEEL_EDGE_WIDE;
            const int drawn = pieces_at(nodes, count, origin + (float)x + 0.5f, 2.0f + (float)y + 0.5f);
            Test_Check(drawn == (steel_edge_open(side, x, y) ? 0 : 1), "every texel of the steel is drawn once and no opening is");
        }
    }
}

/** Bays wider than the openings cut the steel where they end, and narrower ones leave it as the picture has it. */
static void check_bay_end(void) {
    static const float ends[][2] = {{52, 84}, {84, 84}, {86, 86}};
    for (size_t i = 0; i < CONSOLE_SIDES * sizeof ends / sizeof ends[0]; i++) {
        const ConsoleSide side = (ConsoleSide)(i % CONSOLE_SIDES);
        const float *end = ends[i / CONSOLE_SIDES];
        const bool right = side == CONSOLE_SIDE_RIGHT;
        MwuiNode nodes[CONSOLE_STEEL_NODES];
        (void)ConsoleSteel_Build(side, right ? 284.0f - end[0] : end[0], 0.0f, nodes);
        for (int opening = 1; opening <= 2; opening++) {
            const MwuiCells beside = nodes[opening].cells;
            Test_Check((right ? 284.0f - beside.x - beside.w : beside.x) == end[1] && beside.w == 102.0f - end[1], "the steel starts where the hole ends");
        }
    }
}

/** The page that never changes is the steel of bays that keep their width, piece for piece. */
static void check_still_page(void) {
    static const MwuiNode still[] = {PAGE_CONSOLE_LEFT};
    MwuiNode nodes[CONSOLE_STEEL_NODES];
    const int count = ConsoleSteel_Build(CONSOLE_SIDE_LEFT, 52.0f, 0.0f, nodes);
    Test_Check(count == (int)(sizeof still / sizeof still[0]), "both have the same pieces");
    for (int i = 0; i < count; i++) {
        const MwuiCells a = still[i].cells, b = nodes[i].cells, from = still[i].part, to = nodes[i].part;
        Test_Check(a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h, "in the same places");
        Test_Check(from.x == to.x && from.y == to.y && from.w == to.w && from.h == to.h, "with the same parts of the picture");
        Test_Check(strcmp(still[i].text_key, nodes[i].text_key) == 0 && still[i].fit == nodes[i].fit && still[i].hold == nodes[i].hold, "drawn the same way");
    }
}

/** The edge of a drawer that is away is one plate of the inner rail of the right console and its outer trim, with no texel drawn wider. It
 * ends where the console of the drawer ends, so none of it is seen beside the drawer. Only a whole picture of the right console makes it. */
static void check_rest(void) {
    MwuiNode rest[CONSOLE_REST_NODES], drawer[CONSOLE_STEEL_NODES];
    const int count = ConsoleSteel_Build(CONSOLE_SIDE_RIGHT, 200.0f, 0.0f, drawer);
    float end = 0.0f;
    ConsoleSteel_Rest(rest);
    for (int i = 0; i < count; i++) {
        end = fmaxf(end, drawer[i].cells.x + drawer[i].cells.w);
    }
    Test_Check(strcmp(rest[0].text_key, UI_ART_CONSOLE_REST) == 0 && rest[0].hold == MWUI_HOLD_RIGHT, "it is the plate of the edge, held to the right");
    Test_Check(rest[0].part.w == rest[0].cells.w && rest[0].part.h == rest[0].cells.h && rest[0].cells.y == 2.0f && rest[0].cells.h == 217.0f,
               "a texel to a cell, from top to foot");
    Test_Check(rest[0].part.x == 0.0f && rest[0].cells.w == 25.0f && rest[0].cells.x + rest[0].cells.w == end && end == 282.0f,
               "rail and trim, ending with the drawer");
    static uint8_t picture[4 * STEEL_EDGE_WIDE * STEEL_EDGE_HIGH], kept[sizeof picture];
    for (size_t i = 0; i < sizeof picture; i++) {
        picture[i] = (uint8_t)(i % 251);
    }
    memcpy(kept, picture, sizeof picture);
    ConsoleSteel_Join(picture, STEEL_EDGE_WIDE, STEEL_EDGE_HIGH, CONSOLE_SIDE_LEFT);
    ConsoleSteel_Join(picture, 2, 2, CONSOLE_SIDE_RIGHT);
    Test_Check(memcmp(picture, kept, sizeof picture) == 0, "another picture stays as it is");
}

/** The seal turns the texels along the edges of an opening into the steel beside them and leaves every other one alone. */
static void check_seal(void) {
    static uint8_t before[4 * STEEL_EDGE_WIDE * STEEL_EDGE_HIGH], after[sizeof before];
    for (int side = 0; side < CONSOLE_SIDES; side++) {
        steel_edge_paint(before, (ConsoleSide)side);
        before[4 * (12 * STEEL_EDGE_WIDE + 50)] = 7; /* a mark on the lip over the upper opening */
        memcpy(after, before, sizeof after);
        ConsoleSteel_Seal(after, STEEL_EDGE_WIDE, STEEL_EDGE_HIGH, (ConsoleSide)side);
        for (int i = 0; i < STEEL_EDGE_WIDE * STEEL_EDGE_HIGH; i++) {
            const int x = i % STEEL_EDGE_WIDE, y = i / STEEL_EDGE_WIDE;
            bool edge = false;
            for (int near = 0; near < 9 && steel_edge_open((ConsoleSide)side, x, y); near++) {
                edge = edge || !steel_edge_open((ConsoleSide)side, x + near % 3 - 1, y + near / 3 - 1);
            }
            Test_Check(edge ? after[4 * i + 3] == 255 : memcmp(after + 4 * (size_t)i, before + 4 * (size_t)i, 4) == 0,
                       "the edge of an opening is solid and the rest is as it was");
        }
        Test_Check(after[4 * (13 * STEEL_EDGE_WIDE + 50)] == 7 && after[4 * (13 * STEEL_EDGE_WIDE + 51)] == STEEL_EDGE_SHADE, "with the steel beside it");
    }
    uint8_t small[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t kept[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    ConsoleSteel_Seal(small, 2, 2, CONSOLE_SIDE_LEFT);
    Test_Check(memcmp(small, kept, sizeof small) == 0, "a picture of another size stays as it is");
}

/** The openings of the page that never changes are holes with hard edges in every shape of window. */
static void check_edges(void) {
    static const MwuiNode steel[] = {PAGE_CONSOLE_LEFT};
    static const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_console_widen, MWUI_CHILDREN(steel)};
    static const MwuiCells holes[] = {{18, 15, 66, 79}, {18, 128, 66, 78}};
    for (int i = 0; i < WINDOWS; i++) {
        const MwuiRect window = {0.0f, 0.0f, k_windows[i][0], k_windows[i][1]};
        const float cell = fminf(window.x1 / 284.0f, window.y1 / 222.0f);
        MwuiBox boxes[BOXES];
        const int count = mwui_layout(&root, mwui_theme_shared(), window, 1.0f, boxes, BOXES);
        Test_Check(count == CONSOLE_STEEL_STILL_NODES + 1, "the page solves");
        for (int hole = 0; hole < 2; hole++) {
            steel_edge_check(&s_pictures, boxes, count, mwui_square_box(window, &k_console_widen, holes[hole], MWUI_HOLD_LEFT), cell);
        }
    }
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    steel_edge_load(&s_pictures);
    check_cover();
    check_bay_end();
    check_still_page();
    check_seal();
    check_rest();
    check_edges();
    return 0;
}
