/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page of one content pack on the steel square: its title, whether it is on, how many characters, weapons and levels it
 * brings, and GO BACK. Rage Wars, an additive pack and a mod all have the same page. It shows and changes nothing.
 */
#ifndef UI_SCREENS_PACK_SCREEN_H
#define UI_SCREENS_PACK_SCREEN_H

#include "ui/mwui_input.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner id registered in screens.h. */
#define PACK_SCREEN_OWNER 20052

/** The one row that takes the cursor. */
enum { PACK_ROW_BACK = 1 };

/**
 * Opens the page of a pack, or turns the open one to it. The page tells the pack as it is now.
 * @param id PACK_RAGE_WARS_ID, the id of an additive pack or that of a mod, on or off.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id that names none of them, or the refusal of the screen. An unknown id leaves the
 * open page as it was.
 */
int PackScreen_Open(const char *id);

/**
 * Builds the page.
 * @param state Unused.
 * @param focus_id Receives the row the cursor stands on.
 * @return The root node, valid until the next build.
 */
const MwuiNode *PackScreen_Build(void *state, int *focus_id);

/**
 * Takes one menu action of the page.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, or the status of the screen.
 */
int PackScreen_Action(const MwuiAction *action);

/** Registers the page. */
void UI_ScreensPack(void);

#ifdef __cplusplus
}
#endif

#endif
