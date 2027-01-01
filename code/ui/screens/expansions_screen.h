/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Content Packs tab of Content Options (content_screen.h): Turok Rage Wars, locked ON, then the installed packs and
 *         mods, each turned on and off with no restart, and ADD CONTENT, which opens the installer of ROMs, also while a match is
 *         paused. A press on a pack opens its page (pack_screen.h). The tab itself installs and deletes nothing.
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
enum { EXPANSIONS_ROW_RAGE_WARS = 1, EXPANSIONS_ROW_ADD, EXPANSIONS_ROW_END, EXPANSIONS_ROW_PACK = 100 };
enum { EXPANSIONS_NODES = 3 };

/** What the tab shows of a pack or mod. */
typedef struct ExpansionsEntry {
    const char *id;    /* the id of the pack or mod. A game of the table shows its title there in place of the one below */
    const char *title;
    bool on;
    bool fixed; /* it cannot be turned now, so its row is greyed */
} ExpansionsEntry;

/** Composition-root hooks of the tab. */
typedef struct ExpansionsHooks {
    /** Reads the installed pack or mod at index from 0. False past the last. */
    bool (*entry)(void *ctx, size_t index, ExpansionsEntry *out);
    /** Opens the page of the pack or mod at index, on or off. False when it did not open. */
    bool (*open)(void *ctx, size_t index);
    /** Opens the page of Rage Wars. False when it did not open. */
    bool (*open_rage_wars)(void *ctx);
    /** Turns the pack or mod at index on or off, with no restart. */
    void (*turn)(void *ctx, size_t index, bool on);
    /** Opens the installer of ROMs over the page. False when it did not open. The row is greyed without this hook. */
    bool (*add)(void *ctx);
    void *ctx;
} ExpansionsHooks;

/** Binds the composition-root hooks for the tab. */
void Expansions_Bind(const ExpansionsHooks *hooks);

/**
 * Builds the tab from the packs of the moment: TUROK RAGE WARS, their list when there are any, then ADD CONTENT.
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
 * Takes a press or a turn of a row of the tab. A press on a row opens the page of its pack, or the installer. A turn switches a pack or mod and leaves Rage Wars on.
 * @param action The action.
 * @return True when a row took it, so the page is built again.
 */
bool Expansions_Act(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
