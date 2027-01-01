/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two windows in the steel of a console: the upper one with words, a model or a fighter, and the lower one with the
 * arena, a plan, an emblem or numbers. Every page of a console takes its glass, its shutter, its words and its pictures from here.
 * The windows of the right console are the mirror of the left ones.
 *
 * The openings are those of picture 0003 of the menu archive. Words and pictures of a page stand in the room of a window, which keeps
 * SIDE_WINDOW_PAD cells of glass on every side, so nothing touches or crosses the steel. All of it is in cells of a square page held
 * to the side of the console, so it is the same in every window shape.
 */
#ifndef UI_SCREENS_SIDE_WINDOW_H
#define UI_SCREENS_SIDE_WINDOW_H

#include "ui/archive_art.h"
#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"
#include "ui/ui_text.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The windows. Each preview is the upper part of the lower one of its side. */
typedef enum SideWindow {
    SIDE_WINDOW_UPPER,
    SIDE_WINDOW_LOWER,
    SIDE_WINDOW_PREVIEW,
    SIDE_WINDOW_RIGHT_UPPER,
    SIDE_WINDOW_RIGHT_LOWER,
    SIDE_WINDOW_RIGHT_PREVIEW,
    SIDE_WINDOWS
} SideWindow;

/** The box of each window. The glass of the upper one runs a cell under the steel. The lower one is where the game draws the arena. */
#define SIDE_WINDOW_UPPER_CELLS {18, 15, 66, 80}
#define SIDE_WINDOW_LOWER_CELLS CONSOLE_BAY_ARENA
#define SIDE_WINDOW_RIGHT_UPPER_CELLS {200, 15, 66, 80}
#define SIDE_WINDOW_RIGHT_LOWER_CELLS CONSOLE_BAY_DRAWER

/** The cells of glass between the steel and what stands in a window. */
constexpr float SIDE_WINDOW_PAD = 5.0f;
/** The height of the box of a line, and the most cells from one line to the next. */
constexpr float SIDE_WINDOW_LINE_H = 12.0f, SIDE_WINDOW_PITCH = 15.0f;
/** How much larger than the words of a page those of a window are at most. Longer words are as large as fits. */
constexpr float SIDE_WINDOW_LETTERS = 1.3f;

/** The alpha of the dark glass behind the scanlines. */
#define PAGE_GLASS_ALPHA 200
/** The alpha of the scanlines. Their picture is opaque and the cartridge blends it in half, so what is under it shows. */
#define PAGE_SCAN_ALPHA 128

/** The dark glass over a box: a shade with scanlines over it. */
#define SIDE_WINDOW_GLASS(bx, by, bw, bh)                                                                               \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .cells = {(bx), (by), (bw), (bh)}},                           \
        {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,   \
         .cells = {(bx), (by), (bw), (bh)}}
/** The glass of each window. */
#define SIDE_WINDOW_UPPER_GLASS SIDE_WINDOW_GLASS(18, 15, 66, 80)
#define SIDE_WINDOW_LOWER_GLASS SIDE_WINDOW_GLASS(18, 128, 66, 79)

/** The shutter of the lower window: its glass with four dots. The wait is 1 for one that is there only until the arena stands. */
#define SIDE_WINDOW_SHUTTER(wait)                                                                                       \
    {.kind = MWUI_FILL, .alpha = PAGE_GLASS_ALPHA, .waits = (wait), .cells = SIDE_WINDOW_LOWER_CELLS},           \
        {.kind = MWUI_IMAGE, .text_key = UI_ART_SCANLINE, .fit = MWUI_FIT_TILE_DOWN, .alpha = PAGE_SCAN_ALPHA,   \
         .waits = (wait), .cells = SIDE_WINDOW_LOWER_CELLS},                                                            \
        {.kind = MWUI_LABEL, .text_key = "=. . . .", .bare = 1, .thin = 1, .bank = UI_FONT_STYLE_THIN_GOLD,             \
         .align = MWUI_ALIGN_CENTRE, .waits = (wait), .cells = {23, 158, 56, 12}}

/** The lower window on the arena the game draws under the page where UI_ArenaViewportRect puts it. The cartridge shows the shutter until
 * the arena has loaded, and the arena then comes through its glass. The black under the glass clears with it. */
#define SIDE_WINDOW_ARENA(view)                                                                                         \
    {.kind = MWUI_VIEWPORT, .id = (view), .window = MWUI_WINDOW_ARENA, .cells = SIDE_WINDOW_LOWER_CELLS},               \
        {.kind = MWUI_FILL, .waits = 1, .cells = SIDE_WINDOW_LOWER_CELLS}, SIDE_WINDOW_SHUTTER(1)
/** The nodes of SIDE_WINDOW_ARENA. */
enum { SIDE_WINDOW_ARENA_NODES = 5 };

/** The most nodes a page puts in a window, and the most numbers it lists there. */
enum { SIDE_WINDOW_NODES = 12, SIDE_WINDOW_COUNTS = 4 };

/** What stands in a window. */
typedef struct SideWindowPage {
    SideWindow window;
    MwuiNode node[SIDE_WINDOW_NODES];
    int count;
} SideWindowPage;

/** Some lines, one under the other in the middle of a part of the room. They are as large as each other. */
typedef struct SideWindowLines {
    const char *const *key; /* a text key for each */
    int count;
    float top, bottom; /* the part of the room they stand in, both 0 for all of it */
    float pitch;       /* the most cells from one to the next, 0 for SIDE_WINDOW_PITCH. More lines than fit stand closer */
} SideWindowLines;

/** One number of a list. */
typedef struct SideWindowCount {
    const char *label, *value; /* the text keys of its words, at the left, and of the number, at the right */
} SideWindowCount;

/**
 * Gives the box of a window.
 * @param window The window.
 * @return The box in cells.
 */
MwuiCells SideWindow_Box(SideWindow window);

/**
 * Gives the room of a window, which is its box without the padding.
 * @param window The window.
 * @return The room in cells.
 */
MwuiCells SideWindow_Room(SideWindow window);

/**
 * Builds one line in the middle of the room of a window. It shrinks to the width of the room.
 * @param window The window.
 * @param key Its text key.
 * @param bank The bank of the thin font.
 * @param y The first row of its box.
 * @param h The height of its box.
 * @return The label.
 */
MwuiNode SideWindow_Line(SideWindow window, const char *key, int bank, float y, float h);

/**
 * Starts the page of a window with nothing in it.
 * @param page Receives it. It outlives the scene, as every node does.
 * @param window The window.
 */
void SideWindow_Begin(SideWindowPage *page, SideWindow window);

/**
 * Adds a node. A node past SIDE_WINDOW_NODES is a fault of the page and ends the program.
 * @param page The page.
 * @param node The node.
 */
void SideWindow_Add(SideWindowPage *page, MwuiNode node);

/**
 * Adds the glass of the window.
 * @param page The page.
 */
void SideWindow_AddGlass(SideWindowPage *page);

/**
 * Adds the glass of an empty window with its four dots.
 * @param page The page.
 */
void SideWindow_AddShutter(SideWindowPage *page);

/**
 * Adds what is behind the glass of a window that has something moving under its page: black, so nothing shows through.
 * @param page The page.
 */
void SideWindow_AddBlack(SideWindowPage *page);

/**
 * Adds the window on the arena, as SIDE_WINDOW_ARENA has it. It floats, so what comes before it on the page is cut out of its box.
 * @param page The page.
 * @param view The id of the window.
 */
void SideWindow_AddArena(SideWindowPage *page, int view);

/**
 * Adds some lines.
 * @param page The page.
 * @param lines The lines.
 */
void SideWindow_AddLines(SideWindowPage *page, const SideWindowLines *lines);

/**
 * Adds a list of numbers in the middle of the room.
 * @param page The page.
 * @param counts The numbers.
 * @param count How many there are, at most SIDE_WINDOW_COUNTS.
 */
void SideWindow_AddCounts(SideWindowPage *page, const SideWindowCount *counts, int count);

/**
 * Adds the name of what stands in the window, on the lowest line of its room.
 * @param page The page.
 * @param key Its text key.
 */
void SideWindow_AddCaption(SideWindowPage *page, const char *key);

/**
 * Gives the page as a node, held to the side of its console.
 * @param page The page.
 * @return The node, whose children are those of the page.
 */
MwuiNode SideWindow_Page(const SideWindowPage *page);

#ifdef __cplusplus
}
#endif

#endif
