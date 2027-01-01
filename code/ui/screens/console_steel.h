/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel of a console: the picture of the archive, cut around the two openings of its bays.
 *
 * The picture is as fine as the menu grid, one texel to a cell, and the renderer draws it through a linear filter. An opening that is only
 * clear in the picture then ends in a ramp a cell wide, which shows as a faint line around whatever stands in the bay. So no opening is
 * left to the picture: the steel is drawn in pieces that end where an opening starts, on the same whole pixels as the bay, and
 * ConsoleSteel_Seal makes the filter find steel on both sides of each cut.
 */
#ifndef UI_SCREENS_CONSOLE_STEEL_H
#define UI_SCREENS_CONSOLE_STEEL_H

#include <stdint.h>

#include "ui/archive_art.h"
#include "ui/mwui_menu.h"
#include "ui/screens/console_strap.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The box of the left console, right and foot exclusive, and the openings in it: their columns and the rows of the upper and of the lower
 * one. The right console is its mirror. All in cells of the menu grid. */
enum {
    CONSOLE_STEEL_LEFT = 2,
    CONSOLE_STEEL_TOP = 2,
    CONSOLE_STEEL_RIGHT = 102,
    CONSOLE_STEEL_FOOT = 219,
    CONSOLE_OPEN_LEFT = 18,
    CONSOLE_OPEN_RIGHT = 84,
    CONSOLE_UPPER_TOP = 15,
    CONSOLE_UPPER_FOOT = 94,
    CONSOLE_LOWER_TOP = 128,
    CONSOLE_LOWER_FOOT = 206
};

/** The cells of the inner rail and of the outer trim of the right console in the edge of a drawer that is away. */
enum { CONSOLE_REST_RAIL = 15, CONSOLE_REST_TRIM = 10 };

/** A piece of the steel of the left console that stands still, by the columns and rows it starts and ends at. */
#define CONSOLE_STEEL_PIECE(from, top, to, foot)                                                                        \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_LEFT, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_LEFT,              \
     .cells = {(from), (top), (to) - (from), (foot) - (top)},                                                           \
     .part = {(from) - CONSOLE_STEEL_LEFT, (top) - CONSOLE_STEEL_TOP, (to) - (from), (foot) - (top)}}

/** The steel of a left console whose bays keep the width of the cartridge, for the nodes of a page that never change: what
 * ConsoleSteel_Build gives for it. */
#define PAGE_CONSOLE_LEFT                                                                                               \
    CONSOLE_STEEL_PIECE(CONSOLE_STEEL_LEFT, CONSOLE_STEEL_TOP, CONSOLE_OPEN_LEFT, CONSOLE_STEEL_FOOT),                  \
        CONSOLE_STEEL_PIECE(CONSOLE_OPEN_RIGHT, CONSOLE_UPPER_TOP, CONSOLE_STEEL_RIGHT, CONSOLE_UPPER_FOOT),            \
        CONSOLE_STEEL_PIECE(CONSOLE_OPEN_RIGHT, CONSOLE_LOWER_TOP, CONSOLE_STEEL_RIGHT, CONSOLE_LOWER_FOOT),            \
        CONSOLE_STEEL_PIECE(CONSOLE_OPEN_LEFT, CONSOLE_STEEL_TOP, CONSOLE_STEEL_RIGHT, CONSOLE_UPPER_TOP),              \
        CONSOLE_STEEL_PIECE(CONSOLE_OPEN_LEFT, CONSOLE_UPPER_FOOT, CONSOLE_STEEL_RIGHT, CONSOLE_LOWER_TOP),             \
        CONSOLE_STEEL_PIECE(CONSOLE_OPEN_LEFT, CONSOLE_LOWER_FOOT, CONSOLE_STEEL_RIGHT, CONSOLE_STEEL_FOOT)

/** The pieces of a console whose bays keep their width, and the most of one whose bays widen with the window. */
constexpr int CONSOLE_STEEL_STILL_NODES = 6, CONSOLE_STEEL_NODES = 12;

/**
 * Builds the steel of a console.
 * @param side The console.
 * @param bay_end The column the bays end at on their inner side, at 4:3. Bays wider than the openings cut the steel past them.
 * @param gives The share of the cells of bay_extra.h the bays take. The seam of the picture is drawn wider by as many, and the steel on
 *        its inner side moves inward.
 * @param out Receives the pieces, each held to its side.
 * @return How many there are.
 */
int ConsoleSteel_Build(ConsoleSide side, float bay_end, float gives, MwuiNode out[CONSOLE_STEEL_NODES]);

/** The pieces of the edge a drawer leaves at the right of the page while it is away. */
constexpr int CONSOLE_REST_NODES = 1;

/**
 * Builds the edge a drawer of the right console leaves while it is away: the inner rail of that console joined to its outer trim, with no
 * strap, one plate of UI_ART_CONSOLE_REST. It ends where the console itself ends, so nothing of it is seen beside the drawer that is out.
 * @param out Receives the piece, held to the right.
 */
void ConsoleSteel_Rest(MwuiNode out[CONSOLE_REST_NODES]);

/**
 * Makes the picture of the resting edge out of that of the right console: its strap painted out, the outer trim moved up against the inner
 * rail, and the light of the clean steel on both sides run into each other row by row, so no step shows where they meet.
 * @param rgba The picture of the right console, 4 bytes a texel, changed in place. The edge is its first CONSOLE_REST_RAIL +
 *        CONSOLE_REST_TRIM columns. One that has not the size of the archive's console stays as it is.
 * @param width Its width.
 * @param height Its height.
 * @param side The console. The left one has no resting edge and stays as it is.
 */
void ConsoleSteel_Join(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side);

/**
 * Seals the edges of the openings in the picture of a console: the clear texels along the inside of each edge become the steel beside them,
 * so a filter that reads past a cut finds that steel again. What lies further in stays clear, and nothing in an opening is ever drawn.
 * @param rgba The picture, 4 bytes a texel, changed in place. One that has not the size of the archive's console stays as it is.
 * @param width Its width.
 * @param height Its height.
 * @param side The console.
 */
void ConsoleSteel_Seal(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side);

#ifdef __cplusplus
}
#endif

#endif
