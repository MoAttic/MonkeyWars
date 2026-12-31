/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Content Options, the page under Options for what the game plays with. Its selector turns between two tabs: Mods &
 *         Expansions, whose rows are those of expansions_screen.h, and Controller Pak, which shows the pak in the controller of
 *         each player, plugs another one of the shelf, copies one in from anywhere and unplugs it.
 */
#ifndef UI_SCREENS_CONTENT_SCREEN_H
#define UI_SCREENS_CONTENT_SCREEN_H

#include <stdbool.h>
#include <stddef.h>

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner id registered in screens.h and linked from Options (20001). */
#define CONTENT_SCREEN_OWNER 20035

/** The rows of the page. EXPANSIONS_ROW_REFRESH comes before them and the packs, EXPANSIONS_ROW_PACK and on, after them. */
enum {
    CONTENT_ROW_BACK = 2,
    CONTENT_ROW_TAB,
    CONTENT_ROW_PLAYER,    /* whose controller it is */
    CONTENT_ROW_PAK,       /* the pak in it: a turn plugs the next one of the shelf */
    CONTENT_ROW_IMPORT,
    CONTENT_ROW_UNPLUG,
    CONTENT_ROW_OVERWRITE, /* the imported pak takes the place of the one with its name */
    CONTENT_ROW_KEEP_BOTH, /* the imported pak takes a name of its own */
    CONTENT_ROW_CANCEL,
    CONTENT_ROW_END
};

/** Room for the path of a picked file. */
enum { CONTENT_PATH_BYTES = 4096 };

/** What the Controller Pak tab needs of the program around it. */
typedef struct ContentPakHost {
    /** Lets the player pick a pak file from anywhere. The path is empty when the player picked none. */
    int (*pick)(char *path, size_t capacity);
    /** Tells whether the shelf holds another pak under the name of a file. */
    bool (*clashes)(const char *picked);
    /**
     * Copies a picked file onto the shelf, over the pak of the same name or under a name of its own, and gives the path of the
     * copy. The game never uses the picked file itself.
     */
    int (*copy)(const char *picked, bool overwrite, char *path, size_t capacity);
    /** Saves the settings after a controller changed. */
    int (*plugged)(void);
} ContentPakHost;

/**
 * Binds the program around the Controller Pak tab. IMPORT PAK is greyed while none is bound.
 * @param host The calls, which are copied, or nullptr to unbind them.
 */
void Content_PakHostSet(const ContentPakHost *host);

/**
 * Tells whose paks changed since the last call. The players the game loaded from them are on them no more.
 * @return One bit for each zero based player.
 */
unsigned Content_TakeSwapped(void);

/**
 * Builds the page. A rebuild keeps the row under the cursor. An opening and a row the page has no more go to the selector.
 * @param state Unused.
 * @param focus_id Holds the row under the cursor and receives the one the page stands on.
 * @return The root node, valid until the next build.
 */
const MwuiNode *Content_Build(void *state, int *focus_id);

/**
 * Answers the words of a key of the page.
 * @param state Unused.
 * @param key The key.
 * @return The words, or nullptr for a key it has not.
 */
const char *Content_Words(void *state, const char *key);

/** Registers the page. */
void UI_ScreensContent(void);

/**
 * Handles one menu action of the page.
 * @param action The action.
 * @return MOTECH_OK, also for a row the page has not, MOTECH_ERR_INVALID for no action, or the status of the page.
 */
int Content_Action(const MwuiAction *action);

#ifdef __cplusplus
}
#endif

#endif
