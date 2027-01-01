/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_console_strap.c
 * @brief The strap of a console: plain steel when it is off, words that keep to their length and their room when it is on, and a picture
 *        whose strap is painted out with the steel beside it.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../archive_art.h"
#include "../mwui_theme.h"
#include "../screens/console_page.h"
#include "../screens/console_strap.h"
#include "test_check.h"

/** The size of the picture of a console. */
enum { WIDE = 100, HIGH = 217, TEXELS = WIDE * HIGH };

/** The colours of the plate of the test: the steel gets darker down the plate, and nothing of the strap is grey. */
enum { STEEL = 160, STRAP_RED = 250, OUTLINE = 20, OUTSIDE = 70, TOP = 101, FOOT = 119, FIRST = 5, SOCKET_END = 77, EDGE = 87 };

/** Tells whether a solved page has a node with a text key, and gives its box. */
static bool box_of_key(const MwuiBox *boxes, int count, const char *key, MwuiRect *out) {
    for (int i = 0; i < count; i++) {
        if (boxes[i].node->text_key != nullptr && strcmp(boxes[i].node->text_key, key) == 0) {
            *out = boxes[i].rect;
            return true;
        }
    }
    return false;
}

/** A strap that is off is steel alone, on the part of the console that has the line and the socket. */
static void check_off(void) {
    static const char *const plain[CONSOLE_SIDES] = {UI_ART_CONSOLE_PLAIN_LEFT, UI_ART_CONSOLE_PLAIN_RIGHT};
    static const MwuiCells sockets[CONSOLE_SIDES] = {PAGE_SOCKET_LEFT, PAGE_SOCKET_RIGHT};
    static const float whole[CONSOLE_SIDES] = {2.0f, 182.0f};
    for (int side = 0; side < CONSOLE_SIDES; side++) {
        ConsoleStrapPage page;
        const MwuiNode strap = ConsoleStrap_Build(nullptr, (ConsoleSide)side, &page);
        Test_Check(strap.kind == MWUI_PAGE && strap.child_count == 1, "a strap that is off is one node");
        Test_Check(strap.hold == (side == 0 ? MWUI_HOLD_LEFT : MWUI_HOLD_RIGHT), "held to its console, so it slides with the door");
        const MwuiNode *steel = &strap.children[0];
        Test_Check(steel->kind == MWUI_IMAGE && strcmp(steel->text_key, plain[side]) == 0 && steel->id == 0, "of plain steel, with no words and no button");
        Test_Check(steel->cells.x == whole[side] + steel->part.x && steel->cells.y == 2.0f + steel->part.y && steel->cells.w == steel->part.w &&
                       steel->cells.h == steel->part.h,
                   "at the place that part has in the picture");
        const MwuiCells socket = sockets[side];
        Test_Check(steel->cells.x < socket.x && steel->cells.x + steel->cells.w > socket.x + socket.w && steel->cells.y < socket.y &&
                       steel->cells.y + steel->cells.h > socket.y + socket.h,
                   "over all of the socket");
    }
}

/** A strap that is on stays clear of its socket in every shape of window. */
static void check_on(void) {
    static const float windows[][2] = {{640, 480}, {1440, 1080}, {1920, 1080}, {3440, 1440}, {3840, 1080}, {1080, 1920}, {419, 1999}};
    static const char longest[] = "ABCDEFGHIJKL";
    static_assert(sizeof longest - 1 == CONSOLE_STRAP_LETTERS);
    for (size_t i = 0; i < CONSOLE_SIDES * sizeof windows / sizeof windows[0]; i++) {
        const ConsoleSide side = (ConsoleSide)(i % CONSOLE_SIDES);
        const float *window = windows[i / CONSOLE_SIDES];
        ConsoleStrapPage page;
        const ConsoleStrap strap = {.text = longest, .button = PAGE_STRAP_CAP_KEY, .id = 9, .seat = 2, .beside = true};
        MwuiNode pages[1] = {ConsoleStrap_Build(&strap, side, &page)};
        const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_console_widen, MWUI_CHILDREN(pages)};
        MwuiBox boxes[8];
        const int count = mwui_layout(&root, mwui_theme_shared(), (MwuiRect){0, 0, window[0], window[1]}, 1.0f, boxes, 8);
        MwuiRect words, cap;
        Test_Check(count == 6 && box_of_key(boxes, count, "=ABCDEFGHIJKL", &words) && box_of_key(boxes, count, PAGE_STRAP_CAP_KEY, &cap), "the strap solves");
        Test_Check(side == CONSOLE_SIDE_LEFT ? words.x1 <= cap.x0 : words.x0 >= cap.x1, "the words have a room of their own beside the socket");
        Test_Check(page.node[0].fits == 1 && page.node[2].id == 9 && page.node[2].seat == 2 && page.node[2].strap == 1, "they shrink to it, and the press answers");
        const MwuiNode *warm = &page.node[3];
        Test_Check(page.node[2].bar == MWUI_BAR_PAGE && warm->id == 9 && warm->lights == MWUI_LIGHTS_HIGHLIT && warm->kind == MWUI_IMAGE &&
                       strcmp(warm->text_key, side == CONSOLE_SIDE_LEFT ? UI_ART_CONSOLE_WARM_LEFT : UI_ART_CONSOLE_WARM_RIGHT) == 0,
                   "its own steel warms up while it holds the highlight, with no bar over it");
    }
}

/** Words past the length, no words, no button and a button that is no keycap and no number refuse the page. */
static void check_refusals(void) {
    static const ConsoleStrap wrong[] = {{.text = "ABCDEFGHIJKLM", .button = PAGE_STRAP_CAP_KEY}, {.text = "", .button = PAGE_STRAP_CAP_KEY},
                                         {.button = PAGE_STRAP_CAP_KEY},                           {.text = "OPTIONS"},
                                         {.text = "OPTIONS", .button = "=123"},                    {.text = "OPTIONS", .button = "="},
                                         {.text = "OPTIONS", .button = "=1A"},                     {.text = "OPTIONS", .button = "strap.word"}};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        ConsoleStrapPage page;
        MwuiNode pages[1] = {ConsoleStrap_Build(&wrong[i], CONSOLE_SIDE_LEFT, &page)};
        const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_console_widen, MWUI_CHILDREN(pages)};
        MwuiBox boxes[8];
        Test_Check(mwui_layout(&root, mwui_theme_shared(), (MwuiRect){0, 0, 640, 480}, 1.0f, boxes, 8) < 0, "a strap that does not fit is no page");
    }
    ConsoleStrapPage page;
    const ConsoleStrap players = {.text = "PLAYERS", .button = "=2"};
    Test_Check(ConsoleStrap_Build(&players, CONSOLE_SIDE_LEFT, &page).child_count == 2, "a number may stand in the socket, with nothing to press");
}

/** The press of a strap that is off is found by the options input and by no pointer. */
static void check_press(void) {
    const MwuiNode press = ConsoleStrap_Press(7, 0);
    Test_Check(press.id == 7 && press.strap == 1 && press.press == MWUI_PRESS_KEEPS && press.text_key == nullptr, "a press with nothing to draw");
    Test_Check(press.cells.w == 0.0f && press.cells.h == 0.0f && press.bar == MWUI_BAR_NONE, "and no area");
}

/** Makes a plate: steel that darkens down, an outline at both ends and a strap across it. */
static void make_plate(uint8_t *rgba, bool right) {
    for (int i = 0; i < TEXELS; i++) {
        const int x = right ? WIDE - 1 - i % WIDE : i % WIDE, y = i / WIDE;
        int grey = STEEL - y / 4 + (x + y) % 3; /* with a grain */
        if (x < FIRST) {
            grey = OUTSIDE;
        } else if (x == FIRST || x == EDGE) {
            grey = OUTLINE;
        }
        const bool strap = y >= TOP && y < FOOT && x >= FIRST && x < SOCKET_END;
        const uint8_t texel[4] = {(uint8_t)(strap ? STRAP_RED : grey), (uint8_t)(strap ? 0 : grey), (uint8_t)(strap ? 0 : grey), 255};
        memcpy(rgba + 4 * (size_t)i, texel, sizeof texel);
    }
}

/** Nothing of the strap is left, the outline runs on, all else stays, and the two consoles stay mirrors of each other. */
static void check_plain(void) {
    static uint8_t plates[CONSOLE_SIDES][4 * TEXELS], before[4 * TEXELS];
    for (int side = 0; side < CONSOLE_SIDES; side++) {
        make_plate(plates[side], side == 1);
        ConsoleStrap_Plain(plates[side], WIDE, HIGH, (ConsoleSide)side);
    }
    make_plate(before, false);
    for (int i = 0; i < TEXELS; i++) {
        const int x = i % WIDE, y = i / WIDE;
        const uint8_t *left = plates[0] + 4 * (size_t)i, *right = plates[1] + 4 * (size_t)(y * WIDE + WIDE - 1 - x);
        const bool strap = y >= TOP && y < FOOT && x >= FIRST && x < SOCKET_END;
        Test_Check(memcmp(left, right, 4) == 0, "the right console is the mirror of the left one");
        Test_Check(left[0] == left[1] && left[3] == 255, "no colour of the strap is left");
        Test_Check(!strap || abs(left[1] - (x == FIRST ? OUTLINE : STEEL - y / 4)) <= 5, "the steel goes on in the shade of its row");
        Test_Check(strap || abs(left[1] - before[4 * (size_t)i + 1]) <= 5, "and what was plain is as it was");
    }
    uint8_t small[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t kept[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    ConsoleStrap_Plain(small, 2, 2, CONSOLE_SIDE_LEFT);
    Test_Check(memcmp(small, kept, sizeof small) == 0, "a picture of another size stays as it is");
}

/** Only the steel of the strap warms up: the plate, the gold line over it and the shadow under it stay clear. It gets warmer toward the socket,
 * keeps the grain of the steel, and the two consoles are mirrors of each other. */
static void check_heat(void) {
    static uint8_t plates[CONSOLE_SIDES][4 * TEXELS];
    for (int side = 0; side < CONSOLE_SIDES; side++) {
        for (int i = 0; i < TEXELS; i++) {
            const int x = side == 1 ? WIDE - 1 - i % WIDE : i % WIDE, grey = STEEL / 2 + (x + i / WIDE) % 3;
            const uint8_t steel[4] = {(uint8_t)grey, (uint8_t)grey, (uint8_t)grey, 255};
            memcpy(plates[side] + 4 * (size_t)i, steel, sizeof steel);
        }
        ConsoleStrap_Heat(plates[side], WIDE, HIGH, (ConsoleSide)side);
    }
    for (int i = 0; i < TEXELS; i++) {
        const int x = i % WIDE, y = i / WIDE;
        const uint8_t *left = plates[0] + 4 * (size_t)i, *right = plates[1] + 4 * (size_t)(y * WIDE + WIDE - 1 - x);
        const bool strap = y >= TOP && y < FOOT && x >= FIRST && x < SOCKET_END;
        Test_Check(memcmp(left, right, 4) == 0, "the right console is the mirror of the left one");
        Test_Check(strap || left[3] == 0, "nothing but the strap warms up");
        Test_Check(left[0] > left[1] && left[1] > left[2], "and its steel turns to amber");
    }
    static const int along[] = {14, 24, 34, 44, 54};
    for (size_t i = 1; i < sizeof along / sizeof along[0]; i++) {
        const uint8_t *row = plates[0] + 4 * (size_t)(109 * WIDE);
        Test_Check(row[4 * along[i] + 3] > row[4 * along[i - 1] + 3], "warmer toward the socket");
    }
    const uint8_t *socket = plates[0] + 4 * (size_t)(104 * WIDE + 67), *corner = plates[0] + 4 * (size_t)(103 * WIDE + 61);
    Test_Check(socket[3] > 185 && socket[3] < 196 && corner[3] == 0, "where it is round and whole");
    uint8_t small[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    const uint8_t kept[4 * 4] = {1, 2, 3, 4, 5, 6, 7, 8};
    ConsoleStrap_Heat(small, 2, 2, CONSOLE_SIDE_LEFT);
    Test_Check(memcmp(small, kept, sizeof small) == 0, "a picture of another size stays as it is");
}

/** A picture that shows in some columns alone is cut to them, and one outside of them has no width. */
static void check_seen(void) {
    static const MwuiNode children[] = {
        {.kind = MWUI_FILL, .rgb = 1, .hold = MWUI_HOLD_LEFT, .cells = {50, 10, 40, 10}, .seen = {60, 0, 100, 0}},
        {.kind = MWUI_FILL, .rgb = 1, .hold = MWUI_HOLD_LEFT, .cells = {50, 10, 40, 10}, .seen = {10, 0, 60, 0}},
        {.kind = MWUI_FILL, .rgb = 1, .hold = MWUI_HOLD_LEFT, .cells = {50, 10, 40, 10}, .seen = {95, 0, 10, 0}},
        {.kind = MWUI_FILL, .rgb = 1, .hold = MWUI_HOLD_LEFT, .cells = {50, 10, 40, 10}},
    };
    static const MwuiNode root = {.kind = MWUI_PAGE, .square = &k_console_widen, MWUI_CHILDREN(children)};
    static const float shares[][2] = {{0.25f, 0.0f}, {0.0f, 0.5f}, {1.0f, 0.0f}, {0.0f, 0.0f}};
    MwuiBox boxes[8];
    Test_Check(mwui_layout(&root, mwui_theme_shared(), (MwuiRect){0, 0, 284 * 4, 222 * 4}, 1.0f, boxes, 8) == 5, "the page solves");
    for (int i = 0; i < 4; i++) {
        const MwuiBox *box = &boxes[i + 1];
        Test_Check(fabsf(box->cut_left - shares[i][0]) < 0.01f && fabsf(box->cut_right - shares[i][1]) < 0.01f, "the shares that are cut are named");
        Test_Check(fabsf(box->rect.x1 - box->rect.x0 - 160.0f * (1.0f - shares[i][0] - shares[i][1])) < 1.0f, "and the box is what is left");
    }
}

/** The page of the test asks for no keycap. */
int prompt_strap(const char *words, char *out, size_t capacity) {
    (void)words, (void)out, (void)capacity;
    return -1;
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_off();
    check_on();
    check_refusals();
    check_press();
    check_plain();
    check_heat();
    check_seen();
    return 0;
}
