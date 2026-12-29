/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Mods & Expansions tab of Content Options (content_screen.h): the active mods and packs, and the refresh that loads
 *         what was added with no restart. Nothing is installed or switched here. It lists what comes from packs alone, never a
 *         mode the game has built in.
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

/** The rows of the tab that take the cursor, and the most nodes it adds. */
enum { EXPANSIONS_ROW_REFRESH = 1, EXPANSIONS_ROW_END };
enum { EXPANSIONS_NODES = 2 };

/** Composition-root hooks of the tab. */
typedef struct ExpansionsHooks {
    /** Names the active mod or pack at index from 0, nullptr past the last. */
    const char *(*active)(void *ctx, size_t index);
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
 * Answers the words of a key of the tab.
 * @param key The key.
 * @return The words, or nullptr for a key it has not.
 */
const char *Expansions_Words(const char *key);

/**
 * Takes a press or a turn of a row of the tab.
 * @param action The action.
 * @return True when a row took it, so the page is built again.
 */
bool Expansions_Act(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
