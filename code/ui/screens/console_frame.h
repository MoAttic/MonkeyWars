/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console an options page wears when it opens over the pause of a running match or over the mission tree.
 * The rows of the page stand on the glass, the player's fighter turns in the upper bay beside a rack with the loadout, and the
 * lower bay shows the arena. Nothing else of it shows: the rock stands behind the glass and black around it. An options page opened from the
 * main menu wears no console.
 *
 * Two fighters of a Trial share the upper window, so the lower one is free for the arena beside them too. They have no rack, and neither has
 * one who climbs The Netherscape alone and fills that window. A fighter with no rack has its number in the upper inner corner.
 */
#ifndef UI_SCREENS_CONSOLE_FRAME_H
#define UI_SCREENS_CONSOLE_FRAME_H

#include <stdbool.h>

#include "ui/mwui_menu.h"
#include "ui/screens/bay_view.h"
#include "ui/screens/steel_tile.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most badges the upper bay shows, one for each slot of its rack: five guns and a melee weapon of a pack. */
enum { CONSOLE_FRAME_BADGES = 6 };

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
    bool narrow;  /* the bays keep the width of the cartridge in every window: over a paused match and the map of a run. Those of two
                     fighters always do */
    bool wide;    /* a fighter alone fills the upper window and has no rack: over the map of The Netherscape */
    int fighters; /* 1, or 2 who share the upper window */
    ConsoleLoadout loadout; /* of a fighter with a rack */
} ConsoleFrame;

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

/** The pages of the glass and the steel around it. */
enum { CONSOLE_FRAME_PAGES = 2 };

/** What closes the right side of a page: the narrow bar of the cartridge, or the edge a drawer comes out of (ConsoleSteel_Rest). */
typedef enum ConsoleClose { CONSOLE_CLOSE_BAR, CONSOLE_CLOSE_DRAWER, CONSOLE_CLOSES } ConsoleClose;

/**
 * Builds the glass and the steel of a console with its two bays on the left.
 * @param close What closes the right side. The glass ends under it.
 * @param pages Receives the page of the glass and the page of the steel, whose nodes are the same at every call with one close.
 */
void ConsoleFrame_Console(ConsoleClose close, MwuiNode pages[CONSOLE_FRAME_PAGES]);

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
 * Adds the rack of a turning fighter: a steel tile with the engraved weapon (weapon_icon.h) for each item of the loadout, as on
 * weapon select, and a steel plate over every other slot.
 * @param out The nodes, with room for CONSOLE_RACK_NODES more.
 * @param count How many nodes it holds.
 * @param badge The badges of the loadout.
 * @param badges How many there are, at most CONSOLE_FRAME_BADGES are shown.
 * @return The new count.
 */
int ConsoleFrame_Rack(MwuiNode *out, int count, const int *badge, int badges);

/** The most nodes ConsoleFrame_Rack adds: the rack and a tile in each of its six slots. */
enum { CONSOLE_RACK_NODES = 1 + CONSOLE_FRAME_BADGES * STEEL_TILE_NODES };

/** The turning fighters in the upper window of the left console. */
typedef struct ConsoleCrew {
    int id[CONSOLE_FRAME_FIGHTERS]; /* of the window on each, 0 for none */
    int fighters;  /* 1, or 2 who share the window */
    bool wide;     /* one alone fills it and has its number in place of the rack, as two always have */
    bool floats;   /* what comes before them on the page is cut out of their windows */
    const ConsoleLoadout *loadout; /* of the rack, which a fighter without one does not read */
} ConsoleCrew;

/** The nodes of two fighters: two windows, a number of four nodes for each and the line between the two. */
enum { CONSOLE_PAIR_NODES = 11 };

/** The most nodes of the fighters: one window and its rack, which are more than two fighters take. */
enum { CONSOLE_CREW_NODES = 1 + CONSOLE_RACK_NODES };

/**
 * Builds the windows on the turning fighters and what stands beside them. The windows come first.
 * @param out Receives the nodes.
 * @param crew The fighters.
 * @return How many there are.
 */
int ConsoleFrame_Crew(MwuiNode out[CONSOLE_CREW_NODES], const ConsoleCrew *crew);

#ifdef __cplusplus
}
#endif

#endif
