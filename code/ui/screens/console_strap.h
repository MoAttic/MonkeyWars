/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The strap across the middle of a steel console: a line of words and the round socket of the button that presses it.
 *
 * A strap is off until its page names it. The picture of the archive has the line and the socket in the console itself, so a page with
 * its strap off draws plain steel over both and the plate runs on unbroken. That steel is the clean one beside the socket, mirrored. A page that turns its strap on says two things:
 * the words and what stands in the socket. The words have a most length and shrink to their room, so they stay clear of the socket in every
 * window.
 *
 * A strap that holds the highlight, under the pointer or under the cursor of a pad, warms up: its own steel turns to amber toward the socket, in the shape the strap has in the picture, and nothing is
 * laid over it. That is the one highlight of every strap.
 */
#ifndef UI_SCREENS_CONSOLE_STRAP_H
#define UI_SCREENS_CONSOLE_STRAP_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The console a strap lies on. */
typedef enum ConsoleSide { CONSOLE_SIDE_LEFT, CONSOLE_SIDE_RIGHT, CONSOLE_SIDES } ConsoleSide;

/** The most letters of the words of a strap, and of a number that stands in the socket in place of a keycap. */
constexpr int CONSOLE_STRAP_LETTERS = 12, CONSOLE_STRAP_DIGITS = 2;

/** The most nodes of a strap: the words, what stands in the socket, the reach of a press and its warm steel. One that is off is one piece of
 * steel. */
constexpr int CONSOLE_STRAP_NODES = 4;

/** A strap that is on. */
typedef struct ConsoleStrap {
    const char *text;   /* the words themselves, 1 to CONSOLE_STRAP_LETTERS letters */
    const char *button; /* what stands in the socket: PAGE_STRAP_CAP_KEY for the keycap of the input that presses the strap, which the page
                           answers with PageStrapCap, or a literal number of CONSOLE_STRAP_DIGITS digits, as "=2" */
    int id;             /* what a press answers, 0 for a strap that nothing presses */
    int seat;           /* the one seat, from 1, whose strap it is, 0 for every seat */
    bool beside;        /* the words stand against the socket, as on two consoles that face each other, not at the outer edge */
    bool gold;          /* the words are gold, for something new behind the strap */
    const char *tall_as; /* a literal line whose size the words never pass, nullptr for none */
} ConsoleStrap;

/** The nodes and the words of a strap. A page keeps one for each console, as long as its scene. */
typedef struct ConsoleStrapPage {
    MwuiNode node[CONSOLE_STRAP_NODES];
    char text[CONSOLE_STRAP_LETTERS + 2]; /* with the mark of a literal and the NUL */
} ConsoleStrapPage;

/**
 * Builds the strap of a console. It is drawn after the steel. No direction leads to it, and a press leaves every cursor where it stands.
 * @param strap The strap, or nullptr for one that is off.
 * @param side The console.
 * @param page Receives the nodes.
 * @return The page. For a strap that is on without words or a button, or with more letters than it holds, a node the layout refuses.
 */
MwuiNode ConsoleStrap_Build(const ConsoleStrap *strap, ConsoleSide side, ConsoleStrapPage *page);

/**
 * Builds the press of a strap that is off, for a page whose options input still does something. It draws nothing and has no area, so the
 * pointer finds plain steel.
 * @param id What the press answers.
 * @param seat The one seat, from 1, whose press it is, 0 for every seat.
 * @return The button.
 */
MwuiNode ConsoleStrap_Press(int id, int seat);

/**
 * Builds the warm steel of a strap, which shows while its row holds the highlight of the scene. The row itself has the bar MWUI_BAR_PAGE.
 * @param id The row.
 * @param side The console.
 * @return The picture, held to its console.
 */
MwuiNode ConsoleStrap_Warm(int id, ConsoleSide side);

/**
 * Makes the warm steel of a strap out of the picture of its console: each texel of the strap in amber as light as its steel is, stronger toward
 * the socket, and every other texel clear.
 * @param rgba The picture, 4 bytes a texel, changed in place. One that has not the size of the archive's console stays as it is.
 * @param width Its width.
 * @param height Its height.
 * @param side The console.
 */
void ConsoleStrap_Heat(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side);

/**
 * Paints the strap out of the picture of a console. The clean steel between the socket and the inner edge is mirrored over it, in the shade
 * of the rows above and under the strap, and the outline at the outer edge runs on.
 * @param rgba The picture, 4 bytes a texel, changed in place. One that has not the size of the archive's console stays as it is.
 * @param width Its width.
 * @param height Its height.
 * @param side The console.
 */
void ConsoleStrap_Plain(uint8_t *rgba, uint32_t width, uint32_t height, ConsoleSide side);

#ifdef __cplusplus
}
#endif

#endif
