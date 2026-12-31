/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Mods & Expansions tab of Content Options (content_screen.h): the installed packs and mods, each turned on and off
 *         with no restart, and the refresh that loads what was added. It lists what stands on the disk, never a mode the game
 *         has built in, and it installs and deletes nothing.
 */
#ifndef UI_SCREENS_EXPANSIONS_SCREEN_H
#define UI_SCREENS_EXPANSIONS_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The rows of the tab that take the cursor, and the most nodes it adds. The packs count on from EXPANSIONS_ROW_PACK, over the rows
 * of the page. */
enum { EXPANSIONS_ROW_REFRESH = 1, EXPANSIONS_ROW_END = 2, EXPANSIONS_ROW_PACK = 100 };
enum { EXPANSIONS_NODES = 2 };

/** What the tab shows of a pack or mod. */
typedef struct ExpansionsEntry {
    const char *title;
    bool on;
    bool fixed; /* it cannot be turned now, so its row is greyed */
} ExpansionsEntry;

/** Composition-root hooks of the tab. */
typedef struct ExpansionsHooks {
    /** Reads the installed pack or mod at index from 0. False past the last. */
    bool (*entry)(void *ctx, size_t index, ExpansionsEntry *out);
    /** Opens the showcase of the pack or mod at index. False for one with none to show. */
    bool (*open)(void *ctx, size_t index);
    /** Turns the pack or mod at index on or off, with no restart. */
    void (*turn)(void *ctx, size_t index, bool on);
    /** Scans the roms folder and the packs again and loads what is new, with no restart. */
    void (*refresh)(void *ctx);
    void *ctx;
} ExpansionsHooks;

/** Binds the composition-root hooks for the tab. */
void Expansions_Bind(const ExpansionsHooks *hooks);

/**
 * Builds the tab from the packs of the moment: their list, when there are any, and REFRESH.
 * @param out Receives at most EXPANSIONS_NODES nodes.
 * @param lines Receives how many rows they stand high.
 * @return How many nodes there are.
 */
int Expansions_Rows(MwuiNode *out, int *lines);

/**
 * Tells whether the cursor can stand on a pack of the last build.
 * @param id The row.
 * @return True for the row of a pack that can be turned.
 */
bool Expansions_Holds(int id);

/**
 * Answers the words of a key of the tab.
 * @param key The key.
 * @return The words, or nullptr for a key it has not.
 */
const char *Expansions_Words(const char *key);

/**
 * Takes a press or a turn of a row of the tab. A press on a pack row opens its showcase and a turn switches it.
 * @param action The action.
 * @return True when a row took it, so the page is built again.
 */
bool Expansions_Act(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
