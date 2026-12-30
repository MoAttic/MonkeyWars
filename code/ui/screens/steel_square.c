/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rock, the steel bar and the steel square of the screens that choose the players. See steel_square.h.
 */
#include "ui/screens/steel_square.h"

#include "ui/archive_art.h"

/** How much the cartridge blends the scanlines over the rock, out of 255. */
static constexpr int ALPHA_LINES = 97;
/** The pixels of the two halves of the frame: their size, the steel square from the middle to its outer side and the rows of the
 * bar, and the size of the glow. */
enum { FRAME_WIDE = 150, FRAME_HIGH = 114, FRAME_HALF = 59, BAR_ROW = 46, BAR_ROWS = 22, GLOW_WIDE = 22 };
/** The columns a corner of the wide square takes from its picture. The even rail after them stretches to the middle. */
enum { FRAME_CORNER = 20 };

/** The steel square of a page. The glow takes a row of its picture for each row of cells, so a tall square repeats a part of it.
 * Both parts begin on a light line, as the scanlines do, and the steel covers the ends. */
typedef struct Frame {
    float scale, top; /* the window pixels of one pixel of the pictures, and the top of the square */
    float half;       /* the window pixels from the middle to the outer side */
    int corner, bar;  /* the columns of a half that keep their shape, and those the bar shows */
    int glow_top, glow_rows, glow_parts; /* in rows of cells */
    int glow_first, glow_next;           /* the picture row the first part begins at, and how much later each next one */
} Frame;

static const Frame k_frames[] = {
    [STEEL_SQUARE_LARGE] = {7.44f, 176.0f, (float)FRAME_HALF * 7.44f, FRAME_HALF, 88, 38, 84, 2, 0, 26},
    [STEEL_SQUARE_SMALL] = {4.65f, 275.0f, (float)FRAME_HALF * 4.65f, FRAME_HALF, 88, 62, 98, 1, 6, 0},
    [STEEL_SQUARE_WIDE] = {7.44f, 176.0f, 0.5f * (float)MWUI_PAGE_COLUMNS * STEEL_GRID_PX, FRAME_CORNER, 36, 38, 84, 2, 0, 26}};

/** The nodes written so far. */
typedef struct Parts {
    MwuiNode *node;
    int count;
} Parts;

/**
 * Gives the cells of a box of the reference window.
 * @param x0 The left edge in pixels.
 * @param y0 The top edge.
 * @param x1 The right edge.
 * @param y1 The bottom edge.
 * @return The box on the menu grid.
 */
MwuiCells Steel_Px(float x0, float y0, float x1, float y1) {
    return (MwuiCells){0.5f * (float)MWUI_PAGE_COLUMNS + (x0 - STEEL_MIDDLE) / STEEL_GRID_PX,
                       y0 / STEEL_GRID_PX, (x1 - x0) / STEEL_GRID_PX, (y1 - y0) / STEEL_GRID_PX};
}

/**
 * Gives the way from the middle of a square to its outer side.
 * @param size The square.
 * @return The pixels of the reference window.
 */
float SteelSquare_Outer(SteelSquareSize size) {
    return k_frames[size].half;
}

/**
 * Appends a part that stands while the contents of the page come and go.
 * @param parts The nodes.
 * @param node The part.
 */
static void add_steady(Parts *parts, MwuiNode node) {
    node.stays = 1;
    parts->node[parts->count++] = node;
}

/**
 * Appends the scanlines over a box. A box that begins on an even row runs on from the one above it.
 * @param parts The nodes.
 * @param cells The box.
 * @param hold Where its sides stay in a wide window.
 */
static void add_lines(Parts *parts, MwuiCells cells, MwuiHold hold) {
    add_steady(parts, (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN,
                                 .alpha = ALPHA_LINES, .cells = cells, .hold = hold});
}

/**
 * Gives the cells of a box of the frame.
 * @param frame The frame.
 * @param x The left edge in pixels of its pictures from the left side of the square.
 * @param y The top edge from the top of the frame.
 * @param w The width.
 * @param h The height.
 * @return The box on the menu grid.
 */
static MwuiCells frame_cells(const Frame *frame, float x, float y, float w, float h) {
    const float left = STEEL_MIDDLE - frame->half + x * frame->scale, top = frame->top + y * frame->scale;
    return Steel_Px(left, top, left + w * frame->scale, top + h * frame->scale);
}

/**
 * Appends the glow at one side of the square.
 * @param parts The nodes.
 * @param frame The frame.
 * @param key The record.
 * @param x The left edge in cells.
 * @param w The width in cells.
 * @param door The door it slides with.
 */
static void add_glow(Parts *parts, const Frame *frame, const char *key, float x, float w, MwuiDoor door) {
    for (int i = 0; i < frame->glow_parts; ++i) {
        const float first = (float)(frame->glow_first + i * frame->glow_next), rows = (float)frame->glow_rows;
        add_steady(parts, (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_LINES, .door = door,
                                     .part = {0, first, GLOW_WIDE, rows},
                                     .cells = {x, (float)(frame->glow_top + i * frame->glow_rows), w, rows}});
    }
}

/**
 * Appends the scanlines over the whole window, with the glow in their place at the two sides of the square.
 * @param parts The nodes.
 * @param frame The frame.
 */
static void add_lines_and_glow(Parts *parts, const Frame *frame) {
    const float columns = (float)MWUI_PAGE_COLUMNS, top = (float)frame->glow_top;
    const float rows = (float)(frame->glow_parts * frame->glow_rows), under = top + rows;
    const MwuiCells left = frame_cells(frame, 3, 0, GLOW_WIDE, 0);
    const float left_end = left.x + left.w, right = columns - left_end, right_end = columns - left.x;
    add_lines(parts, (MwuiCells){0, 0, columns, top}, MWUI_HOLD_SPAN);
    add_lines(parts, (MwuiCells){0, top, left.x, rows}, MWUI_HOLD_LEFT_CENTRE);
    add_lines(parts, (MwuiCells){left_end, top, right - left_end, rows}, MWUI_HOLD_CENTRE);
    add_lines(parts, (MwuiCells){right_end, top, left.x, rows}, MWUI_HOLD_CENTRE_RIGHT);
    add_lines(parts, (MwuiCells){0, under, columns, (float)MWUI_PAGE_ROWS - under}, MWUI_HOLD_SPAN);
    add_glow(parts, frame, UI_ART_PAK_GLOW_LEFT, left.x, left.w, MWUI_DOOR_LEFT);
    add_glow(parts, frame, UI_ART_PAK_GLOW_RIGHT, right, left.w, MWUI_DOOR_RIGHT);
}

/**
 * Appends a part of the picture of one side of the frame.
 * @param parts The nodes.
 * @param door The side.
 * @param part The part of the picture in its own pixels.
 * @param cells The box.
 * @param hold Where the sides of the box stay in a wide window.
 */
static void add_steel(Parts *parts, MwuiDoor door, MwuiCells part, MwuiCells cells, MwuiHold hold) {
    add_steady(parts, (MwuiNode){.kind = MWUI_IMAGE, .text_key = door == MWUI_DOOR_LEFT ? UI_ART_PAK_FRAME_LEFT : UI_ART_PAK_FRAME_RIGHT,
                                 .fit = MWUI_FIT_STRETCH, .part = part, .cells = cells, .hold = hold, .door = door});
}

/**
 * Appends the two halves of the square: the corners in their shape, then the rails between them and the middle.
 * @param parts The nodes.
 * @param frame The frame.
 */
static void add_square(Parts *parts, const Frame *frame) {
    const float corner = (float)frame->corner, rail = (float)(FRAME_HALF - frame->corner);
    const float wide = 2.0f * frame->half / frame->scale, reach = 0.5f * wide - corner;
    add_steel(parts, MWUI_DOOR_LEFT, (MwuiCells){FRAME_WIDE - FRAME_HALF, 0, corner, FRAME_HIGH},
              frame_cells(frame, 0, 0, corner, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_steel(parts, MWUI_DOOR_RIGHT, (MwuiCells){rail, 0, corner, FRAME_HIGH},
              frame_cells(frame, wide - corner, 0, corner, FRAME_HIGH), MWUI_HOLD_CENTRE);
    if (frame->corner == FRAME_HALF) {
        return; /* the whole half keeps its shape */
    }
    add_steel(parts, MWUI_DOOR_LEFT, (MwuiCells){(float)(FRAME_WIDE - FRAME_HALF) + corner, 0, rail, FRAME_HIGH},
              frame_cells(frame, corner, 0, reach, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_steel(parts, MWUI_DOOR_RIGHT, (MwuiCells){0, 0, rail, FRAME_HIGH},
              frame_cells(frame, corner + reach, 0, reach, FRAME_HIGH), MWUI_HOLD_CENTRE);
}

/**
 * Builds what a page wears: the rock, which the cartridge shades evenly from its middle row to black at the top and the bottom, the
 * scanlines and the steel with the glow at the two sides of the square. The bar runs on to the edges of a window wider than the
 * pictures.
 * @param size The square.
 * @param out Receives the nodes, the first of the page.
 * @return How many there are.
 */
int SteelSquare_Build(SteelSquareSize size, MwuiNode out[STEEL_SQUARE_NODES]) {
    const Frame *frame = &k_frames[size];
    const float columns = (float)MWUI_PAGE_COLUMNS, half = 0.5f * (float)MWUI_PAGE_ROWS;
    Parts parts = {.node = out};
    add_steady(&parts, (MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = 1, .hold = MWUI_HOLD_SPAN,
                                  .cells = {0, 0, columns, half}});
    add_steady(&parts, (MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = -1, .hold = MWUI_HOLD_SPAN,
                                  .cells = {0, half, columns, half}});
    add_lines_and_glow(&parts, frame);
    /* The bar goes from each edge of the window to the square, as wide as it has to be, without the dark columns that end it. */
    const MwuiCells square = frame_cells(frame, 0, BAR_ROW, 2.0f * frame->half / frame->scale, BAR_ROWS);
    const float bar = (float)frame->bar;
    add_steel(&parts, MWUI_DOOR_LEFT, (MwuiCells){(float)(FRAME_WIDE - FRAME_HALF) - bar, BAR_ROW, bar, BAR_ROWS},
              (MwuiCells){0, square.y, square.x, square.h}, MWUI_HOLD_LEFT_CENTRE);
    add_steel(&parts, MWUI_DOOR_RIGHT, (MwuiCells){FRAME_HALF, BAR_ROW, bar, BAR_ROWS},
              (MwuiCells){square.x + square.w, square.y, square.x, square.h}, MWUI_HOLD_CENTRE_RIGHT);
    add_square(&parts, frame);
    return parts.count;
}
