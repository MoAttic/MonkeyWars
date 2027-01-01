/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The rock, the steel bar and the steel square of the screens that choose the players. See steel_square.h.
 */
#include "ui/screens/steel_square.h"

#include <math.h>

#include "ui/archive_art.h"

/** How much the cartridge blends the scanlines over the rock and over a slot, out of 255. */
static constexpr int ALPHA_LINES = 97, ALPHA_SLOT_LINES = 64;
/** The pixels of the two halves of the frame: their size, the steel square from the middle to its outer side and the rows of the
 * bar, and the size of the glow. */
enum { FRAME_WIDE = 150, FRAME_HIGH = 114, FRAME_HALF = 59, BAR_ROW = 46, BAR_ROWS = 22, GLOW_WIDE = 22 };
/** The columns a corner takes from its picture, and those the bar shows. The even rail after a corner stretches to the middle. */
enum { FRAME_CORNER = 20, BAR_COLUMNS = 36 };
/** The window pixels of one pixel of the pictures, the top of the square and the way from the middle to its outer side. */
static constexpr float FRAME_SCALE = 7.44f, FRAME_TOP = 176.0f, FRAME_REACH = 0.5f * (float)MWUI_PAGE_COLUMNS * STEEL_GRID_PX;
/** The glow takes a row of its picture for each row of cells, so the tall square repeats a part of it: its top and the height of a part
 * in rows of cells, the parts, and how much later in the picture each next one begins. Both parts begin on a light line, as the
 * scanlines do, and the steel covers the ends. */
enum { GLOW_TOP = 38, GLOW_ROWS = 84, GLOW_PARTS = 2, GLOW_NEXT = 26 };

/** The picture of the figure has a frame around it. The part leaves it out, with a clear texel to spare on every side. The figure
 * fills its part and the skull does not fill its picture, so the figure takes a smaller share of a slot and the two weigh alike. */
#define HUMAN_SLOT .symbol = UI_ART_FIGURE, .part = {5, 3, 20, 18}, .across = 26.0f, .down = 26.0f
const SteelSlot STEEL_SLOT_HUMAN = {HUMAN_SLOT, .ink = 0x2C1A00, .light = 0xFFAB00, .ground = 0xC88500};
const SteelSlot STEEL_SLOT_HUMAN_DIM = {HUMAN_SLOT, .ink = 0x261600, .light = 0xB07600, .ground = 0x8A5C00};
const SteelSlot STEEL_SLOT_HUMAN_DARK = {HUMAN_SLOT, .ink = 0x1C1000, .light = 0x684500, .ground = 0x523600};
#define BOT_SLOT .symbol = UI_ART_SKULL, .part = {0, 0, 32, 32}, .across = 32.0f, .down = 32.0f
const SteelSlot STEEL_SLOT_BOT = {BOT_SLOT, .ink = 0xF8FBFF, .light = 0x666E7A, .ground = 0x505862};
const SteelSlot STEEL_SLOT_BOT_DIM = {BOT_SLOT, .ink = 0xABADB0, .light = 0x464C54, .ground = 0x373D44};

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
 * @param x The left edge in pixels of its pictures from the left side of the square.
 * @param y The top edge from the top of the frame.
 * @param w The width.
 * @param h The height.
 * @return The box on the menu grid.
 */
static MwuiCells frame_cells(float x, float y, float w, float h) {
    const float left = STEEL_MIDDLE - FRAME_REACH + x * FRAME_SCALE, top = FRAME_TOP + y * FRAME_SCALE;
    return Steel_Px(left, top, left + w * FRAME_SCALE, top + h * FRAME_SCALE);
}

/**
 * Appends the glow at one side of the square.
 * @param parts The nodes.
 * @param key The record.
 * @param x The left edge in cells.
 * @param w The width in cells.
 * @param door The door it slides with.
 */
static void add_glow(Parts *parts, const char *key, float x, float w, MwuiDoor door) {
    for (int i = 0; i < GLOW_PARTS; ++i) {
        add_steady(parts, (MwuiNode){.kind = MWUI_IMAGE, .text_key = key, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_LINES, .door = door,
                                     .part = {0, (float)(i * GLOW_NEXT), GLOW_WIDE, GLOW_ROWS},
                                     .cells = {x, (float)(GLOW_TOP + i * GLOW_ROWS), w, GLOW_ROWS}});
    }
}

/**
 * Appends the scanlines over the whole window, with the glow in their place at the two sides of the square.
 * @param parts The nodes.
 */
static void add_lines_and_glow(Parts *parts) {
    const float columns = (float)MWUI_PAGE_COLUMNS, top = (float)GLOW_TOP;
    const float rows = (float)(GLOW_PARTS * GLOW_ROWS), under = top + rows;
    const MwuiCells left = frame_cells(3, 0, GLOW_WIDE, 0);
    const float left_end = left.x + left.w, right = columns - left_end, right_end = columns - left.x;
    add_lines(parts, (MwuiCells){0, 0, columns, top}, MWUI_HOLD_SPAN);
    add_lines(parts, (MwuiCells){0, top, left.x, rows}, MWUI_HOLD_LEFT_CENTRE);
    add_lines(parts, (MwuiCells){left_end, top, right - left_end, rows}, MWUI_HOLD_CENTRE);
    add_lines(parts, (MwuiCells){right_end, top, left.x, rows}, MWUI_HOLD_CENTRE_RIGHT);
    add_lines(parts, (MwuiCells){0, under, columns, (float)MWUI_PAGE_ROWS - under}, MWUI_HOLD_SPAN);
    add_glow(parts, UI_ART_PAK_GLOW_LEFT, left.x, left.w, MWUI_DOOR_LEFT);
    add_glow(parts, UI_ART_PAK_GLOW_RIGHT, right, left.w, MWUI_DOOR_RIGHT);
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
 */
static void add_square(Parts *parts) {
    const float corner = (float)FRAME_CORNER, rail = (float)(FRAME_HALF - FRAME_CORNER);
    const float wide = 2.0f * FRAME_REACH / FRAME_SCALE, reach = 0.5f * wide - corner;
    add_steel(parts, MWUI_DOOR_LEFT, (MwuiCells){FRAME_WIDE - FRAME_HALF, 0, corner, FRAME_HIGH}, frame_cells(0, 0, corner, FRAME_HIGH),
              MWUI_HOLD_CENTRE);
    add_steel(parts, MWUI_DOOR_RIGHT, (MwuiCells){rail, 0, corner, FRAME_HIGH}, frame_cells(wide - corner, 0, corner, FRAME_HIGH),
              MWUI_HOLD_CENTRE);
    add_steel(parts, MWUI_DOOR_LEFT, (MwuiCells){(float)(FRAME_WIDE - FRAME_HALF) + corner, 0, rail, FRAME_HIGH},
              frame_cells(corner, 0, reach, FRAME_HIGH), MWUI_HOLD_CENTRE);
    add_steel(parts, MWUI_DOOR_RIGHT, (MwuiCells){0, 0, rail, FRAME_HIGH}, frame_cells(corner + reach, 0, reach, FRAME_HIGH),
              MWUI_HOLD_CENTRE);
}

/**
 * Builds what a page wears: the rock, which the cartridge shades evenly from its middle row to black at the top and the bottom, the
 * scanlines and the steel with the glow at the two sides of the square. The bar runs on to the edges of a window wider than the
 * pictures.
 * @param out Receives the nodes, the first of the page.
 * @return How many there are.
 */
int SteelSquare_Build(MwuiNode out[STEEL_SQUARE_NODES]) {
    const float columns = (float)MWUI_PAGE_COLUMNS, half = 0.5f * (float)MWUI_PAGE_ROWS;
    Parts parts = {.node = out};
    add_steady(&parts, (MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = 1, .hold = MWUI_HOLD_SPAN,
                                  .cells = {0, 0, columns, half}});
    add_steady(&parts, (MwuiNode){.kind = MWUI_FILL, .alpha = 255, .fade_down = -1, .hold = MWUI_HOLD_SPAN,
                                  .cells = {0, half, columns, half}});
    add_lines_and_glow(&parts);
    /* The bar goes from each edge of the window to the square, as wide as it has to be, without the dark columns that end it. */
    const MwuiCells square = frame_cells(0, BAR_ROW, 2.0f * FRAME_REACH / FRAME_SCALE, BAR_ROWS);
    add_steel(&parts, MWUI_DOOR_LEFT, (MwuiCells){FRAME_WIDE - FRAME_HALF - BAR_COLUMNS, BAR_ROW, BAR_COLUMNS, BAR_ROWS},
              (MwuiCells){0, square.y, square.x, square.h}, MWUI_HOLD_LEFT_CENTRE);
    add_steel(&parts, MWUI_DOOR_RIGHT, (MwuiCells){FRAME_HALF, BAR_ROW, BAR_COLUMNS, BAR_ROWS},
              (MwuiCells){square.x + square.w, square.y, square.x, square.h}, MWUI_HOLD_CENTRE_RIGHT);
    add_square(&parts);
    return parts.count;
}

/**
 * Builds one slot: its plate, lighter toward the top, the symbol in the middle and the scanlines over both.
 * @param slot Who is in it.
 * @param cells Its box.
 * @param out Receives the nodes.
 * @return How many there are.
 */
int SteelSlot_Build(const SteelSlot *slot, MwuiCells cells, MwuiNode out[STEEL_SLOT_NODES]) {
    const float texel = fminf(cells.w / slot->across, cells.h / slot->down);
    const float wide = texel * slot->part.w, high = texel * slot->part.h;
    int count = 0;
    out[count++] = (MwuiNode){.kind = MWUI_FILL, .rgb = slot->ground, .cells = cells};
    out[count++] = (MwuiNode){.kind = MWUI_FILL, .rgb = slot->light, .fade_down = 1, .cells = cells};
    out[count++] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = slot->symbol, .fit = MWUI_FIT_STRETCH, .part = slot->part, .rgb = slot->ink,
                              .cells = {cells.x + 0.5f * (cells.w - wide), cells.y + 0.5f * (cells.h - high), wide, high}};
    out[count++] = (MwuiNode){.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = ALPHA_SLOT_LINES,
                              .cells = cells};
    return count;
}
