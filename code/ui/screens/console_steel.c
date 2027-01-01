/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel of a console, cut around the openings of its bays. See console_steel.h.
 */
#include "ui/screens/console_steel.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/** The size of the picture of a console. */
enum { STEEL_WIDE = CONSOLE_STEEL_RIGHT - CONSOLE_STEEL_LEFT, STEEL_HIGH = CONSOLE_STEEL_FOOT - CONSOLE_STEEL_TOP };

/** The two columns of the steel beside the round socket of its strap, which are alike from the top to the foot. A console with wider
 * bays draws them wider and the rest of its picture as it is. */
enum { SEAM_LEFT = 80, SEAM_RIGHT = 82 };

/** The rows of the two openings. */
static const struct {
    int top, foot;
} k_openings[] = {{CONSOLE_UPPER_TOP, CONSOLE_UPPER_FOOT}, {CONSOLE_LOWER_TOP, CONSOLE_LOWER_FOOT}};
enum { OPENINGS = sizeof k_openings / sizeof k_openings[0] };

/** The rows over, between and under them. */
static const struct {
    int top, foot;
} k_bands[] = {{CONSOLE_STEEL_TOP, CONSOLE_UPPER_TOP}, {CONSOLE_UPPER_FOOT, CONSOLE_LOWER_TOP}, {CONSOLE_LOWER_FOOT, CONSOLE_STEEL_FOOT}};
enum { BANDS = sizeof k_bands / sizeof k_bands[0] };

static_assert(CONSOLE_STEEL_STILL_NODES == 1 + OPENINGS + BANDS && CONSOLE_STEEL_NODES == 1 + OPENINGS + 3 * BANDS);

/** What differs between the consoles: the picture, the side it is held to and the column it starts at. */
static const struct {
    const char *art;
    MwuiHold hold;
    float edge;
} k_sides[CONSOLE_SIDES] = {[CONSOLE_SIDE_LEFT] = {UI_ART_CONSOLE_LEFT, MWUI_HOLD_LEFT, CONSOLE_STEEL_LEFT},
                            [CONSOLE_SIDE_RIGHT] = {UI_ART_CONSOLE_RIGHT, MWUI_HOLD_RIGHT, MWUI_PAGE_COLUMNS - CONSOLE_STEEL_RIGHT}};

/** A console and what its bays take of a wide window. */
typedef struct Steel {
    ConsoleSide side;
    float gives;
} Steel;

/** What a piece does while the bays widen: the outer steel stands still, the seam widens and the inner steel moves inward. */
typedef enum SteelMove { STEEL_STANDS, STEEL_WIDENS, STEEL_MOVES } SteelMove;

/**
 * Builds a piece of the steel.
 * @param steel The console.
 * @param move What it does while the bays widen.
 * @param box The columns and rows it starts and ends at on the left console. On the right one it is the mirror of that.
 * @return The node.
 */
static MwuiNode piece(const Steel *steel, SteelMove move, MwuiRect box) {
    const float wide = box.x1 - box.x0, high = box.y1 - box.y0;
    const float moves = move == STEEL_MOVES ? steel->gives : 0.0f;
    const float widens = move == STEEL_WIDENS ? steel->gives : 0.0f;
    float x = box.x0;
    MwuiGrow grow = {.x = moves, .w = widens};
    if (steel->side == CONSOLE_SIDE_RIGHT) {
        x = (float)MWUI_PAGE_COLUMNS - box.x1;
        grow.x = -moves - widens;
    }
    return (MwuiNode){.kind = MWUI_IMAGE,
                      .text_key = k_sides[steel->side].art,
                      .fit = MWUI_FIT_STRETCH,
                      .hold = k_sides[steel->side].hold,
                      .grow = grow,
                      .cells = {x, box.y0, wide, high},
                      .part = {x - k_sides[steel->side].edge, box.y0 - (float)CONSOLE_STEEL_TOP, wide, high}};
}

int ConsoleSteel_Build(ConsoleSide side, float bay_end, float gives, MwuiNode out[CONSOLE_STEEL_NODES]) {
    const Steel steel = {.side = side, .gives = gives};
    const float bays = side == CONSOLE_SIDE_RIGHT ? (float)MWUI_PAGE_COLUMNS - bay_end : bay_end;
    const float inner = fmaxf(bays, CONSOLE_OPEN_RIGHT);
    int count = 0;
    out[count++] = piece(&steel, STEEL_STANDS, (MwuiRect){CONSOLE_STEEL_LEFT, CONSOLE_STEEL_TOP, CONSOLE_OPEN_LEFT, CONSOLE_STEEL_FOOT});
    for (int i = 0; i < OPENINGS; i++) {
        const MwuiRect beside = {inner, (float)k_openings[i].top, CONSOLE_STEEL_RIGHT, (float)k_openings[i].foot};
        out[count++] = piece(&steel, STEEL_MOVES, beside);
    }
    for (int i = 0; i < BANDS; i++) {
        const float top = (float)k_bands[i].top, foot = (float)k_bands[i].foot;
        if (!(gives > 0.0f)) {
            out[count++] = piece(&steel, STEEL_STANDS, (MwuiRect){CONSOLE_OPEN_LEFT, top, CONSOLE_STEEL_RIGHT, foot});
            continue;
        }
        out[count++] = piece(&steel, STEEL_STANDS, (MwuiRect){CONSOLE_OPEN_LEFT, top, SEAM_LEFT, foot});
        out[count++] = piece(&steel, STEEL_WIDENS, (MwuiRect){SEAM_LEFT, top, SEAM_RIGHT, foot});
        out[count++] = piece(&steel, STEEL_MOVES, (MwuiRect){SEAM_RIGHT, top, CONSOLE_STEEL_RIGHT, foot});
    }
    return count;
}

void ConsoleSteel_Rest(MwuiNode out[CONSOLE_REST_NODES]) {
    static constexpr float RIGHT = (float)(MWUI_PAGE_COLUMNS - CONSOLE_STEEL_LEFT), HIGH = (float)STEEL_HIGH;
    static constexpr float WIDE = (float)(CONSOLE_REST_RAIL + CONSOLE_REST_TRIM);
    out[0] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_REST, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_RIGHT,
                        .cells = {RIGHT - WIDE, CONSOLE_STEEL_TOP, WIDE, HIGH}, .part = {0.0f, 0.0f, WIDE, HIGH}};
}

/** The clean steel beside the join of the resting edge: its columns on the side of the rail and on the side of the trim. The outline of the
 * plate ends both. */
enum { JOIN_RAIL = 2, JOIN_TRIM = 4, JOIN_FIRST = CONSOLE_REST_RAIL - JOIN_RAIL, JOIN_COLUMNS = JOIN_RAIL + JOIN_TRIM };

/**
 * Runs the light of the two sides of the join into each other along a row: the mean of each side becomes a ramp from one to the other, and
 * the grain of each texel stays on it.
 * @param row The clean steel of the row, JOIN_COLUMNS texels.
 */
static void even_row(uint8_t *row) {
    for (int channel = 0; channel < 3; channel++) {
        float rail = 0.0f, trim = 0.0f;
        for (int i = 0; i < JOIN_COLUMNS; i++) {
            const float shade = (float)row[4 * i + channel];
            if (i < JOIN_RAIL) {
                rail += shade / (float)JOIN_RAIL;
            } else {
                trim += shade / (float)JOIN_TRIM;
            }
        }
        for (int i = 0; i < JOIN_COLUMNS; i++) {
            const float ramp = rail + (trim - rail) * ((float)i + 0.5f) / (float)JOIN_COLUMNS;
            const float shade = (float)row[4 * i + channel] - (i < JOIN_RAIL ? rail : trim) + ramp;
            row[4 * i + channel] = (uint8_t)lroundf(fminf(fmaxf(shade, 0.0f), 255.0f));
        }
    }
}

void ConsoleSteel_Join(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side) {
    if (width != (uint32_t)STEEL_WIDE || height != (uint32_t)STEEL_HIGH || side != CONSOLE_SIDE_RIGHT) {
        return;
    }
    ConsoleStrap_Plain(rgba, width, height, side);
    for (int y = 0; y < STEEL_HIGH; y++) {
        uint8_t *row = rgba + (size_t)4 * (size_t)y * STEEL_WIDE;
        uint8_t *end = row + 4 * (CONSOLE_REST_RAIL + CONSOLE_REST_TRIM);
        memmove(row + 4 * CONSOLE_REST_RAIL, row + 4 * (STEEL_WIDE - CONSOLE_REST_TRIM), (size_t)4 * CONSOLE_REST_TRIM);
        memcpy(end, end - 4, 4); /* a filter that reads past the edge finds it again */
        even_row(row + 4 * JOIN_FIRST);
    }
}

/**
 * Finds the texel of the steel beside an edge texel of an opening.
 * @param at The column or row of the texel.
 * @param from The first one of the opening.
 * @param to The one past its last.
 * @return The column or row past the edge the texel lies on, or its own when it lies on none.
 */
static int past_edge(int at, int from, int to) {
    if (at == from) {
        return from - 1;
    }
    return at == to - 1 ? to : at;
}

void ConsoleSteel_Seal(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side) {
    if (width != (uint32_t)STEEL_WIDE || height != (uint32_t)STEEL_HIGH) {
        return;
    }
    static constexpr int LEFT = CONSOLE_OPEN_LEFT - CONSOLE_STEEL_LEFT, RIGHT = CONSOLE_OPEN_RIGHT - CONSOLE_STEEL_LEFT;
    const int first = side == CONSOLE_SIDE_RIGHT ? STEEL_WIDE - RIGHT : LEFT, end = first + RIGHT - LEFT;
    for (int i = 0; i < OPENINGS; i++) {
        const int top = k_openings[i].top - CONSOLE_STEEL_TOP, foot = k_openings[i].foot - CONSOLE_STEEL_TOP;
        for (int y = top; y < foot; y++) {
            for (int x = first; x < end; x++) {
                const int from_x = past_edge(x, first, end), from_y = past_edge(y, top, foot);
                if (from_x != x || from_y != y) {
                    memcpy(rgba + (size_t)4 * (size_t)(y * STEEL_WIDE + x), rgba + (size_t)4 * (size_t)(from_y * STEEL_WIDE + from_x), 4);
                }
            }
        }
    }
}
