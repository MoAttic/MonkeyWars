/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the menu seam for the tests that link the UI slice without the cartridge game: the registry
 * calls these three, and a test that routes an action fakes the router itself.
 */
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"

/**
 * Takes the action the registry routes to the game and answers it handled.
 * @param owner The screen owner.
 * @param action The solved action.
 * @return MOTECH_OK.
 */
int G_MenuAction(int owner, const MwuiAction *action)
{
    (void)owner;
    (void)action;
    return MOTECH_OK;
}

/**
 * Ignores a screen opening.
 * @param owner The screen owner.
 */
void G_MenuOpened(int owner)
{
    (void)owner;
}

/**
 * Ignores a screen closing.
 * @param owner The screen owner.
 */
void G_MenuClosed(int owner)
{
    (void)owner;
}
