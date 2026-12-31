/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The parts every console page of the cartridge shares, as nodes of an MWUI_PAGE.
 *
 * Every box is in cells of the menu grid, read from pages 7, 8, 20 and 25 of the menu resource archive.
 */
#ifndef UI_SCREENS_CONSOLE_PAGE_H
#define UI_SCREENS_CONSOLE_PAGE_H

#include "ui/archive_art.h"
#include "ui/bay_extra.h"
#include "ui/mwui_menu.h"
#include "ui/prompt_line.h"
#include "ui/screens/bay_view.h"
#include "ui/ui_text.h"

/** The alpha of the dark glass behind the scanlines. */
#define PAGE_GLASS_ALPHA 200

/** The alpha of the scanlines. Their picture is opaque and the cartridge blends it in half, so what is under it shows. */
#define PAGE_SCAN_ALPHA 128

/** The cells a spare box of a console page keeps clear of the right edge, where the bar stands. */
enum { PAGE_SPARE_RIGHT = 12 };

/** A console page keeps its cells square. The left console stays at the left edge, the bar at the right one and the glass
 * widens between them up to 16:9. A wider window leaves the rest free on both sides. A spare box keeps clear of the bar. The
 * bays of its one console widen with it where a rack stands beside them (console_frame.h). */
[[maybe_unused]] static const MwuiWiden k_console_widen = {.most = (float)MWUI_PAGE_ROWS * 16.0f / 9.0f,
                                                          .right = PAGE_SPARE_RIGHT,
                                                          .consoles = 1,
                                                          .extra = BAY_EXTRA_MOST};

/** The same page with narrow bays, which keep the width of the cartridge in every window: for two fighters and for the map of a
 * run, so the box with the arena, its name and its goal has room beside them, and for the options over a paused match. */
[[maybe_unused]] static const MwuiWiden k_narrow_widen = {.most = (float)MWUI_PAGE_ROWS * 16.0f / 9.0f, .right = PAGE_SPARE_RIGHT, .consoles = 1};

/** The pages of HONORS take every width. Their glass stands between the console and the bar, and a grid that scrolls runs on
 * behind both. */
[[maybe_unused]] static const MwuiWiden k_honors_widen = {.left = 102, .right = 20, .behind = 10};

/** The bays of a console are as wide as this page lets them, narrow or as wide as the window has room for. */
static inline const MwuiWiden *PageConsoleWiden(bool narrow) {
    return narrow ? &k_narrow_widen : &k_console_widen;
}

/** What the bays beside a rack do with the cells they gain, and what stands in the middle of the glass: its left end moves by all
 * of them and its right end stays, so the middle moves by half. */
#define PAGE_BAY_GROWS {.w = 1.0f}
#define PAGE_MIDDLE_GROWS {.x = 0.5f}

/** The two columns of the steel beside the round socket of its strap, which are alike from the top to the foot. A console with
 * wider bays draws them wider and the rest of its picture as it is. */
enum { PAGE_SEAM_LEFT = 80, PAGE_SEAM_RIGHT = 202, PAGE_SEAM_COLUMNS = 2 };

/**
 * Makes a layer of the glass give way to the bays beside it.
 * @param layer The layer, held to a side of the glass or to both.
 * @param left How many cells the left edge moves in for each one a bay gains.
 * @param right The same for the right edge.
 * @return The layer.
 */
static inline MwuiNode PageGlassGives(MwuiNode layer, float left, float right) {
    if (layer.hold == MWUI_HOLD_RIGHT) {
        layer.grow = (MwuiGrow){.x = -right};
    } else {
        layer.grow = (MwuiGrow){.x = left, .w = layer.hold == MWUI_HOLD_SPAN ? -left - right : 0.0f};
    }
    return layer;
}

/** The cell rows over which each end of a pane of glass clears into what is behind it. */
#define PAGE_SOFT_ROWS 10

/** Marks a layer of the pane that reaches from one cell row to another. */
#define PAGE_SOFT(top_row, bottom_row) .soft = {(top_row), (bottom_row), PAGE_SOFT_ROWS}

/** Scanlines over a box. */
#define PAGE_SCANLINES(bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,              \
     .cells = {(bx), (by), (bw), (bh)}}

/** A picture of the archive stretched over a box. */
#define PAGE_PICTURE(key, bx, by, bw, bh)                                                                               \
    {.kind = MWUI_IMAGE, .text_key = (key), .fit = MWUI_FIT_STRETCH, .cells = {(bx), (by), (bw), (bh)}}

/** The dark glass of a bay: a shade with scanlines over it. */
#define PAGE_BAY_GLASS(bx, by, bw, bh)                                                                                  \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {(bx), (by), (bw), (bh)}},                                  \
    PAGE_SCANLINES(bx, by, bw, bh)

/** The glass between the consoles, from bx, bw cells wide: a shade that clears downward, scanlines and the gold edges.
 * The pane is soft at both ends. */
#define PAGE_SCREEN_GLASS(bx, bw)                                                                                       \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .hold = MWUI_HOLD_SPAN,                              \
     .cells = {(bx), 18, (bw), 184}, PAGE_SOFT(18, 202)},                                                               \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,              \
     .hold = MWUI_HOLD_SPAN, .cells = {(bx) + 22, 18, (bw) - 44, 184}, PAGE_SOFT(18, 202)},                             \
    PAGE_WIDE_GLOW(UI_ART_GLASS_LEFT, MWUI_HOLD_LEFT, (bx), 18, 0, 183, 18, 202),                                       \
    PAGE_WIDE_GLOW(UI_ART_GLASS_RIGHT, MWUI_HOLD_RIGHT, (bx) + (bw) - 22, 18, 0, 183, 18, 202)

/** The glass between two consoles that stand apart, on a square page: a pane of the rock, the shade over it that clears
 * downward, the scanlines and the gold edges, from bx, bw cells wide, by down and bh high. The pane is soft at both ends. */
#define PAGE_WIDE_GLASS(bx, by, bw, bh)                                                                                 \
    {.kind = MWUI_FILL, .rock = 1, .hold = MWUI_HOLD_SPAN, .cells = {(bx), (by), (bw), (bh)},                           \
     PAGE_SOFT(by, (by) + (bh))},                                                                                       \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .fade_down = 1, .hold = MWUI_HOLD_SPAN,                              \
     .cells = {(bx), (by), (bw), (bh)}, PAGE_SOFT(by, (by) + (bh))},                                                    \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,              \
     .hold = MWUI_HOLD_SPAN, .cells = {(bx) + 22, (by), (bw) - 44, (bh)}, PAGE_SOFT(by, (by) + (bh))}

/** Some rows of a glow at an edge of a glass, on the side hold names, of the pane from the row top to the row end. It
 * carries scanlines of its own, so it is blended as they are and runs on into them. */
#define PAGE_WIDE_GLOW(key, side, bx, by, row, rows, top, end)                                                          \
    {.kind = MWUI_IMAGE, .text_key = (key), .fit = MWUI_FIT_STRETCH, .alpha = PAGE_SCAN_ALPHA, .hold = (side),          \
     .pane = 1, .cells = {(bx), (by), 22, (rows)}, .part = {0, (row), 22, (rows)}, PAGE_SOFT(top, end)}

/** The columns of empty squares a wide window shows on each side of the grid of a page, the nearest first: how strongly each
 * is drawn beside the grid itself, out of 100. The last one stands for every column past it. */
static const int k_page_ring_share[] = {38, 25, 16, 13, 10, 8, 6, 5};

/**
 * Gives the alpha of an empty square beside a grid.
 * @param ring The columns between it and the grid, 0 for the one next to it.
 * @param full The alpha a square of the grid itself would have.
 * @return The alpha, at least 1.
 */
static inline int PageRingAlpha(int ring, int full) {
    const int last = (int)(sizeof k_page_ring_share / sizeof k_page_ring_share[0]) - 1;
    const int alpha = full * k_page_ring_share[ring < last ? ring : last] / 100;
    return alpha > 1 ? alpha : 1;
}

/** The square in cells of the totem that stands for a mode with no model, in a bay. */
static const float k_page_totem_side = 34.0f;

/** Words of the thin font from one of its banks. */
#define PAGE_WORDS(key, bank_of_font, place, bx, by, bw, bh)                                                            \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = (bank_of_font), .align = (place),             \
     .cells = {(bx), (by), (bw), (bh)}}

/** The sets of consoles the cartridge pages wear, the chrome of a root page. Screens of one set change in place. The map page looks
 * like the setup pages and has a set of its own, so its doors part and shut on the way from the mode page and back. */
enum { PAGE_CHROME_RACKS = 1, PAGE_CHROME_SETUP, PAGE_CHROME_MAPS, PAGE_CHROME_BADGES, PAGE_CHROME_WARRIORS, PAGE_CHROME_CAREER };

/** The steel of the two sides: the left console and the narrow bar, each held to its side so it slides as a door. */
#define PAGE_CONSOLE_LEFT                                                                                               \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_LEFT, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_LEFT,              \
     .cells = {2, 2, 100, 217}}
#define PAGE_CONSOLE_BAR                                                                                                \
    {.kind = MWUI_IMAGE, .text_key = UI_ART_CONSOLE_BAR, .fit = MWUI_FIT_STRETCH, .hold = MWUI_HOLD_RIGHT,              \
     .cells = {264, 5, 26, 209}}

/** The words on the strap of the left console, which end short of its round socket. */
#define PAGE_STRAP_WORDS(key)                                                                                           \
    {.kind = MWUI_LABEL, .text_key = (key), .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,                     \
     .align = MWUI_ALIGN_LEFT, .hold = MWUI_HOLD_LEFT, .cells = {17, 105, 44, 13}}

/** The text key of the keycap of the input that presses a strap, which PageStrapCap answers. */
#define PAGE_STRAP_CAP_KEY "strap.cap"

/** The room of a keycap in the round socket of each console, 12 cells high as a cap of 13 lines is on a picture of 240, with its middle
 * on that of the socket: 69.5 cells across on the left console and its mirror on the right one, and 111.5 down. */
#define PAGE_SOCKET_LEFT {62, 105.5f, 15, 12}
#define PAGE_SOCKET_RIGHT {207, 105.5f, 15, 12}
/** How many times larger than the thin letters a keycap asks to be. It ends as large as its socket. */
constexpr float PAGE_STRAP_CAP_LETTERS = 2.0f;

/** The keycap of the input that presses the strap of the left console, in the middle of its round socket. */
#define PAGE_STRAP_KEYCAP                                                                                               \
    {.kind = MWUI_LABEL, .text_key = PAGE_STRAP_CAP_KEY, .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_STRAP,        \
     .letters = PAGE_STRAP_CAP_LETTERS, .align = MWUI_ALIGN_CENTRE, .hold = MWUI_HOLD_LEFT, .cells = PAGE_SOCKET_LEFT}

/**
 * Gives the words of PAGE_STRAP_CAP_KEY.
 * @return The keycap, empty when no input presses a strap, or nullptr for a keycap that does not read.
 */
static inline const char *PageStrapCap(void) {
    static char cap[PROMPT_LINE_BYTES];
    return prompt_strap("", cap, sizeof cap) == MOTECH_OK ? cap : nullptr;
}

/** The left side of the match setup pages, for a page held left: the upper bay, the console and the words of its strap. */
#define PAGE_SETUP_LEFT(strap_key) PAGE_BAY_GLASS(18, 15, 66, 80), PAGE_CONSOLE_LEFT, PAGE_STRAP_WORDS(strap_key)

/** The glass of a match setup page: a pane of the rock under it. The page around it is black, as on the cartridge. */
#define PAGE_SETUP_GLASS                                                                                                \
    {.kind = MWUI_FILL, .rock = 1, .hold = MWUI_HOLD_SPAN, .cells = {90, 18, 187, 184}, PAGE_SOFT(18, 202)},            \
        PAGE_SCREEN_GLASS(90, 187)

/** The chrome of the match setup pages: the glass, the left side and the narrow bar. */
#define PAGE_SETUP_CONSOLE(left)                                                                                        \
    PAGE_SETUP_GLASS, {.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(left)}, PAGE_CONSOLE_BAR

/** The root of every page in the setup console: the mode, the map, Match Options, the bot configuration, the match start notice, the
 * mission tree and the options over a match or over the tree. It is black above and under its glass, and the rock stands behind
 * the glass alone, so nothing behind the menu shows past it. Takes the children, as MWUI_CHILDREN or by hand. */
#define PAGE_SETUP_ROOT(...)                                                                                            \
    {.kind = MWUI_PAGE, .square = &k_console_widen, .chrome = PAGE_CHROME_SETUP, .black_surround = 1, __VA_ARGS__}

/** The glass of an empty lower bay with its four dots. The wait is 1 for a bay that shows it only until its arena stands. */
#define PAGE_EMPTY_BAY(wait)                                                                                            \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .waits = (wait), .cells = CONSOLE_BAY_ARENA},                        \
        {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,          \
         .waits = (wait), .cells = CONSOLE_BAY_ARENA},                                                                  \
        {.kind = MWUI_LABEL, .text_key = "=. . . .", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,             \
         .align = MWUI_ALIGN_CENTRE, .waits = (wait), .cells = {18, 158, 66, 12}}

/** The lower bay of the left console, a window on the arena the game draws under the page where UI_ArenaViewportRect puts it. The cartridge shows the empty bay
 * there until the arena has loaded, and the arena then comes through its glass. The black under the glass clears with it. */
#define PAGE_ARENA_BAY(view)                                                                                            \
    {.kind = MWUI_VIEWPORT, .id = (view), .window = MWUI_WINDOW_ARENA, .cells = CONSOLE_BAY_ARENA},                     \
        {.kind = MWUI_FILL, .waits = 1, .cells = CONSOLE_BAY_ARENA}, PAGE_EMPTY_BAY(1)
/** The nodes of PAGE_ARENA_BAY. */
enum { PAGE_ARENA_BAY_NODES = 5 };
/** The lower bay for a Gauntlet, which has no one arena. */
#define PAGE_GAUNTLET_BAY PAGE_EMPTY_BAY(0)

#endif
