/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The strap across the middle of a steel console. See console_strap.h.
 */
#include "ui/screens/console_strap.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/archive_art.h"
#include "ui/screens/console_page.h"

/** The steps of a button no direction leads from. */
static const MwuiStep k_no_step = {0};

/** The size of the picture of a console, and what is painted plain in it: the columns of the left one from the outline to the clean steel,
 * and the rows. The clean steel ends at the inner edge of the plate. */
enum {
    PLATE_WIDE = 100,
    PLATE_HIGH = 217,
    PLAIN_FIRST = 5,
    PLAIN_END = 78,
    CLEAN_END = 87,
    PLAIN_TOP = 99,
    PLAIN_FOOT = 120
};

/** A console: its plain picture, the warm steel of its strap and the box of that part of both, and the boxes of its strap. */
static const struct {
    const char *plain, *warm;
    MwuiCells steel, words, socket, reach;
    MwuiHold hold;
} k_sides[CONSOLE_SIDES] = {
    {UI_ART_CONSOLE_PLAIN_LEFT, UI_ART_CONSOLE_WARM_LEFT, {7, 101, 73, 21}, {16, 105, 44, 13}, PAGE_SOCKET_LEFT, {15, 103, 62, 15}, MWUI_HOLD_LEFT},
    {UI_ART_CONSOLE_PLAIN_RIGHT, UI_ART_CONSOLE_WARM_RIGHT, {204, 101, 73, 21}, {224, 105, 44, 13}, PAGE_SOCKET_RIGHT, {207, 103, 62, 15}, MWUI_HOLD_RIGHT},
};
static_assert(PLAIN_END - PLAIN_FIRST == 73 && PLAIN_FOOT - PLAIN_TOP == 21, "the box holds all that is painted");

/** A picture of a console, read as if it were the left one. */
typedef struct Plate {
    uint8_t *rgba;
    bool mirrored;
} Plate;

/** Finds a texel of a plate. */
static uint8_t *texel(Plate plate, int x, int y) {
    return plate.rgba + (size_t)4 * ((size_t)y * PLATE_WIDE + (size_t)(plate.mirrored ? PLATE_WIDE - 1 - x : x));
}

/**
 * Finds the shade a column of the plate would have in a row with no strap: on the way from the rows above it to those under it.
 * @param plate The plate.
 * @param x The column.
 * @param y The row.
 * @param channel The channel.
 * @return The shade.
 */
static float shade(Plate plate, int x, int y, int channel) {
    enum { BESIDE = 3 };
    float over = 0.0f, under = 0.0f;
    for (int i = 0; i < BESIDE; i++) {
        over += (float)texel(plate, x, PLAIN_TOP - 1 - i)[channel] / (float)BESIDE;
        under += (float)texel(plate, x, PLAIN_FOOT + i)[channel] / (float)BESIDE;
    }
    return over + (under - over) * ((float)(y - PLAIN_TOP) + 0.5f) / (float)(PLAIN_FOOT - PLAIN_TOP);
}

void ConsoleStrap_Plain(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side) {
    if (width != (uint32_t)PLATE_WIDE || height != (uint32_t)PLATE_HIGH) {
        return;
    }
    const Plate plate = {.rgba = rgba, .mirrored = side == CONSOLE_SIDE_RIGHT};
    const int clean = CLEAN_END - PLAIN_END;
    for (int y = PLAIN_TOP; y < PLAIN_FOOT; y++) {
        for (int x = PLAIN_FIRST; x < PLAIN_END; x++) {
            /* back and forth over the clean steel, from its edge outward, so no two columns that meet differ */
            const int step = (PLAIN_END - 1 - x) % (2 * clean);
            const int from = PLAIN_END + (step < clean ? step : 2 * clean - 1 - step);
            for (int channel = 0; channel < 3; channel++) {
                const float grain = x == PLAIN_FIRST ? 0.0f : (float)texel(plate, from, y)[channel] - shade(plate, from, y, channel);
                texel(plate, x, y)[channel] = (uint8_t)lroundf(fminf(fmaxf(shade(plate, x, y, channel) + grain, 0.0f), 255.0f));
            }
            texel(plate, x, y)[3] = 255;
        }
    }
}

/** Holds a share between 0 and 1. */
static float share_of(float value) {
    return fminf(fmaxf(value, 0.0f), 1.0f);
}

/**
 * Finds how warm a texel of the left console gets. The strap narrows from the outline to its round socket, and its gold line and its shadow
 * stay as they are. All numbers are columns and rows of the picture.
 * @param x The column.
 * @param y The row.
 * @return 0 outside of the strap to 1 at the socket.
 */
static float heat_at(int x, int y) {
    /* the upper and the lower edge of the steel of the strap at column 0, how each runs, and where the steel meets the socket */
    static constexpr float TOP = 101.8f, TOP_RUNS = 0.054f, FOOT = 117.2f, FOOT_RUNS = -0.075f, MEETS = 60.0f;
    static constexpr float SOCKET_X = 67.5f, SOCKET_Y = 109.5f, SOCKET_INSIDE = 7.5f;
    static constexpr float COLD = 12.0f, HOT = 58.0f; /* the warmth begins at the first column and is whole at the second */
    const float across = (float)x + 0.5f, down = (float)y + 0.5f;
    const float over = down - TOP - TOP_RUNS * across, under = FOOT + FOOT_RUNS * across - down;
    const float line = across < MEETS ? share_of(fminf(over, under) + 0.5f) : 0.0f;
    const float socket = share_of(SOCKET_INSIDE - hypotf(across - SOCKET_X, down - SOCKET_Y) + 0.5f);
    return fmaxf(line * share_of((across - COLD) / (HOT - COLD)), socket);
}

void ConsoleStrap_Heat(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side) {
    /* how the amber of the steel goes with its light, and the most it covers */
    static constexpr float AMBER[3] = {2.3f, 1.35f, 0.25f}, STRENGTH = 0.75f;
    if (width != (uint32_t)PLATE_WIDE || height != (uint32_t)PLATE_HIGH) {
        return;
    }
    const Plate plate = {.rgba = rgba, .mirrored = side == CONSOLE_SIDE_RIGHT};
    for (int i = 0; i < PLATE_WIDE * PLATE_HIGH; i++) {
        const int x = i % PLATE_WIDE, y = i / PLATE_WIDE;
        uint8_t *steel = texel(plate, x, y);
        const float light = (float)(steel[0] + steel[1] + steel[2]) / 3.0f;
        for (int channel = 0; channel < 3; channel++) {
            steel[channel] = (uint8_t)lroundf(fminf(light * AMBER[channel], 255.0f));
        }
        steel[3] = (uint8_t)lroundf(255.0f * STRENGTH * heat_at(x, y));
    }
}

/** Builds the part of a picture of a console that holds its strap, in its place on the console. */
static MwuiNode strap_piece(ConsoleSide side, const char *key) {
    const MwuiCells steel = k_sides[side].steel;
    const float first = side == CONSOLE_SIDE_RIGHT ? (float)(PLATE_WIDE - PLAIN_END) : (float)PLAIN_FIRST;
    return (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .hold = k_sides[side].hold, .cells = steel,
                      .part = {first, (float)PLAIN_TOP, steel.w, steel.h}};
}

MwuiNode ConsoleStrap_Warm(int id, ConsoleSide side) {
    MwuiNode warm = strap_piece(side, k_sides[side].warm);
    warm.id = id;
    warm.lights = MWUI_LIGHTS_HIGHLIT;
    return warm;
}

/**
 * Builds a strap that is off.
 * @param side The console.
 * @param nodes Receives the steel.
 * @return How many nodes there are.
 */
static int build_off(ConsoleSide side, MwuiNode nodes[CONSOLE_STRAP_NODES]) {
    nodes[0] = strap_piece(side, k_sides[side].plain);
    return 1;
}

/** Tells whether words have a letter and no more of them than a strap holds. */
static bool words_fit(const char *text) {
    const size_t letters = text != nullptr ? strlen(text) : 0;
    return letters > 0 && letters <= (size_t)CONSOLE_STRAP_LETTERS;
}

/** Tells whether something may stand in the socket: the keycap, or a number of a digit or two. */
static bool button_fits(const char *button) {
    if (button == nullptr || strcmp(button, PAGE_STRAP_CAP_KEY) == 0) {
        return button != nullptr;
    }
    const size_t digits = button[0] == MWUI_LITERAL_PREFIX ? strspn(button + 1, "0123456789") : 0;
    return digits > 0 && digits <= (size_t)CONSOLE_STRAP_DIGITS && button[1 + digits] == '\0';
}

/**
 * Builds a strap that is on.
 * @param strap The strap, which fits.
 * @param side The console.
 * @param page Receives the nodes and the words.
 * @return How many nodes there are.
 */
static int build_on(const ConsoleStrap *strap, ConsoleSide side, ConsoleStrapPage *page) {
    const bool right = side == CONSOLE_SIDE_RIGHT;
    page->text[0] = MWUI_LITERAL_PREFIX;
    memcpy(page->text + 1, strap->text, strlen(strap->text) + 1);
    const int bank = strap->gold ? UI_FONT_STYLE_THIN_GOLD : UI_FONT_STYLE_THIN_STRAP;
    const MwuiAlign align = strap->beside == right ? MWUI_ALIGN_LEFT : MWUI_ALIGN_RIGHT;
    page->node[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = page->text, .bare = 1, .thin = 1, .fits = 1, .tall_as = strap->tall_as,
                               .bank = bank, .align = align, .cells = k_sides[side].words};
    page->node[1] = (MwuiNode){.kind = MWUI_LABEL, .text_key = strap->button, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,
                               .letters = strcmp(strap->button, PAGE_STRAP_CAP_KEY) == 0 ? PAGE_STRAP_CAP_LETTERS : 0.0f,
                               .align = MWUI_ALIGN_CENTRE, .cells = k_sides[side].socket};
    if (strap->id == 0) {
        return 2;
    }
    page->node[2] = ConsoleStrap_Press(strap->id, strap->seat);
    page->node[2].cells = k_sides[side].reach;
    page->node[2].bar = MWUI_BAR_PAGE;
    page->node[3] = ConsoleStrap_Warm(strap->id, side);
    return CONSOLE_STRAP_NODES;
}

MwuiNode ConsoleStrap_Press(int id, int seat) {
    return (MwuiNode){.kind = MWUI_BUTTON, .id = id, .bare = 1, .strap = 1, .say = MWUI_SAY_STRAP, .press = MWUI_PRESS_KEEPS, .seat = seat,
                      .step = &k_no_step};
}

MwuiNode ConsoleStrap_Build(const ConsoleStrap *strap, ConsoleSide side, ConsoleStrapPage *page) {
    int count = 0;
    if (strap == nullptr) {
        count = build_off(side, page->node);
    } else if (words_fit(strap->text) && button_fits(strap->button)) {
        count = build_on(strap, side, page);
    } else {
        const char *text = strap->text ? strap->text : "";
        const char *button = strap->button ? strap->button : "";
        (void)fprintf(stderr, "console strap: \"%s\" with \"%s\" does not fit, the words have 1 to %d letters\n", text, button, CONSOLE_STRAP_LETTERS);
        return (MwuiNode){.kind = MWUI_GRID}; /* a grid with no columns does not solve */
    }
    return (MwuiNode){.kind = MWUI_PAGE, .hold = k_sides[side].hold, .children = page->node, .child_count = count};
}
