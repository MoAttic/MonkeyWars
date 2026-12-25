/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The steel console an options page wears when it opens over a page that has one: the pause of a running match and
 * the mission tree of the Trials. The rows of the page stand on the glass, the player's fighter and loadout show in the upper
 * bay and the arena shows through the lower one. An options page opened from the main menu wears no console.
 */
#ifndef UI_SCREENS_CONSOLE_FRAME_H
#define UI_SCREENS_CONSOLE_FRAME_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most badges the upper bay shows, the slots of a rack less the one of its OK. */
enum { CONSOLE_FRAME_BADGES = 5, CONSOLE_FRAME_WORDS = 72 };

/** What the console shows. */
typedef struct ConsoleFrame {
    bool up;       /* the options pages wear the console */
    bool turning;  /* the fighter stands in 3D in the upper bay beside a rack, else the bay holds the portrait picture */
    int portrait;  /* the archive picture of the fighter, negative for none */
    int badge[CONSOLE_FRAME_BADGES]; /* the archive pictures of the loadout */
    int badges;    /* how many of them there are */
    char heading[CONSOLE_FRAME_WORDS]; /* the literal words over the glass, empty for none */
    char name[CONSOLE_FRAME_WORDS];    /* the literal words under it, empty for none */
    char strap[CONSOLE_FRAME_WORDS];   /* the literal words on the strap, dim since the button is pressed, empty for none */
} ConsoleFrame;

/** The boxes of the two bays, in cells of the menu grid. The game draws the turning fighter and the arena in them. */
#define CONSOLE_BAY_FIGHTER {18, 15, 34, 79}
#define CONSOLE_BAY_ARENA {18, 128, 66, 79}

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
 *         nullptr for a missing page or more pages than the console keeps.
 */
const MwuiNode *ConsoleFrame_Wrap(const MwuiNode *page);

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

/** The lifelines the lower rack of a Trials run shows. */
enum { CONSOLE_FRAME_LIFELINES = 2 };

/**
 * Adds the lower rack of a Trials run: a picture for each lifeline, an open slot for a free one and steel plates over the
 * other four.
 * @param out The nodes, with room for CONSOLE_RACK_NODES more.
 * @param count How many nodes it holds.
 * @param picture The archive pictures of the lifelines.
 * @param pictures How many there are, at most CONSOLE_FRAME_LIFELINES.
 * @return The new count.
 */
int ConsoleFrame_Lifelines(MwuiNode *out, int count, const int *picture, int pictures);

#ifdef __cplusplus
}
#endif

#endif
