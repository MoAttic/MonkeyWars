/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console an options page wears when it opens over the pause of a running match or over the mission tree.
 * The rows of the page stand on the glass, the player's fighter turns in the upper bay beside a rack with the loadout, and the
 * lower bay shows the arena, or the second fighter and their rack in a trial for two. Nothing else of it shows: the rock stands behind the glass and black around it. An
 * options page opened from the main menu wears no console.
 */
#ifndef UI_SCREENS_CONSOLE_FRAME_H
#define UI_SCREENS_CONSOLE_FRAME_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most badges the upper bay shows, the slots of a rack less the one of its OK. */
enum { CONSOLE_FRAME_BADGES = 5 };

/** The most fighters the bays of a console hold. */
enum { CONSOLE_FRAME_FIGHTERS = 2 };

/** The rack of one fighter. */
typedef struct ConsoleLoadout {
    int badge[CONSOLE_FRAME_BADGES]; /* the archive pictures of the loadout */
    int badges;                      /* how many of them there are */
} ConsoleLoadout;

/** What the console shows. */
typedef struct ConsoleFrame {
    bool up;      /* the options pages wear the console */
    bool narrow;  /* the bays keep the width of the cartridge in every window, as those of two fighters always do */
    int fighters; /* 1 with the arena in the lower bay, 2 with a fighter in each */
    ConsoleLoadout loadout[CONSOLE_FRAME_FIGHTERS];
} ConsoleFrame;

/** The boxes of the bays at 4:3, in cells of the menu grid: the first fighter above, and below the arena or the second fighter.
 * On a wider window every one of them, except on a narrow console and on one of two fighters (PageConsoleWiden), gains the cells bay_extra.h gives, and the rack, the inner end of the steel and the glass
 * move to the right by as many. The game draws its 3D in the same boxes. */
#define CONSOLE_BAY_FIGHTER {18, 15, 34, 79}
#define CONSOLE_BAY_ARENA {18, 128, 66, 79}
#define CONSOLE_BAY_SECOND {18, 128, 34, 79}

/** The bar over the mission tree of two fighters, whose bays have no room for the arena: its box, which widens with the window, and
 * the window on the arena in it. The glass under it reaches from the first row to the second. */
#define CONSOLE_BAR {105, 3, 158, 56}
#define CONSOLE_BAR_ARENA {111, 9, 86, 43}
enum { CONSOLE_BAR_GLASS_TOP = 62, CONSOLE_BAR_GLASS_FOOT = 214 };

/**
 * Sets what the options pages wear from their next build on.
 * @param frame The console, or nullptr for none.
 */
void ConsoleFrame_Set(const ConsoleFrame *frame);

/**
 * Reads the console in force.
 * @return The console, with up false when the pages wear none.
 */
const ConsoleFrame *ConsoleFrame_Get(void);

/**
 * Puts a page on the glass of the console in force.
 * @param page The root panel of the page, in storage of its own that outlives the scene.
 * @return The page itself when no console is in force, else a cartridge page with the rows of the panel on its glass, or
 *         nullptr for a missing page, more pages than the console keeps or a count of fighters it has no bays for.
 */
const MwuiNode *ConsoleFrame_Wrap(const MwuiNode *page);

/** The pages of the glass and the steel around it, and the nodes of each. */
enum { CONSOLE_FRAME_PAGES = 2 };

/**
 * Builds the glass and the steel of a console whose bays have a rack beside them.
 * @param barred True for the glass under the bar of two fighters.
 * @param pages Receives the page of the glass and the page of the steel, whose nodes are the same at every call.
 */
void ConsoleFrame_Console(bool barred, MwuiNode pages[CONSOLE_FRAME_PAGES]);

/**
 * Builds the window on what the game draws in a bay beside a rack.
 * @param id The id of the node, 0 for none.
 * @param cells The box of the bay.
 * @return The node.
 */
MwuiNode ConsoleFrame_Bay(int id, MwuiCells cells);

/**
 * Adds the parts of a bay that is no fighter, each as wide as the bay.
 * @param out The nodes, with room for all of them.
 * @param count How many nodes it holds.
 * @param parts The parts.
 * @param part_count How many there are.
 * @return The new count.
 */
int ConsoleFrame_BayParts(MwuiNode *out, int count, const MwuiNode *parts, int part_count);

/**
 * Adds the rack of a turning fighter: a badge for each item of the loadout and a steel plate over every other slot.
 * @param out The nodes, with room for CONSOLE_RACK_NODES more.
 * @param count How many nodes it holds.
 * @param lower True for the rack of the lower bay.
 * @param badge The archive pictures of the loadout.
 * @param badges How many there are, at most CONSOLE_FRAME_BADGES are shown.
 * @return The new count.
 */
int ConsoleFrame_Rack(MwuiNode *out, int count, bool lower, const int *badge, int badges);

/** The most nodes ConsoleFrame_Rack adds: the rack and its six slots. */
enum { CONSOLE_RACK_NODES = 7 };

#ifdef __cplusplus
}
#endif

#endif
