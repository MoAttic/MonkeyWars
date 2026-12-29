/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The actions of HONORS: the glass hub opens AWARDS, the CAREER CONSOLE and N64 MEDALS over itself, and each of them closes
 * back to it. What a page does with its own grid is in ui/screens/honors_screens.c.
 */
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/MENU_SEAM.H"

#include "motech/status.h"
#include "ui/screens/honors_screens.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/**
 * Opens a page of the hub.
 * @param owner The page.
 * @return MOTECH_OK or the refusal of the page.
 */
static int open_page(int owner) {
    Awards_Prepare();
    Honors_Enter(owner);
    return UI_ScreenOpen(owner);
}

/**
 * Answers the hub.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row the hub has not, or the status of the screen change.
 */
static int hub_action(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(HONORS_OWNER_HUB);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case HONORS_ID_AWARDS:
        return open_page(HONORS_OWNER_AWARDS);
    case HONORS_ID_CAREER:
        return open_page(HONORS_OWNER_CAREER);
    case HONORS_ID_MEDALS:
        return UI_ScreenOpen(BADGES_OWNER);
    case HONORS_ID_BACK:
        return UI_ScreenClose(HONORS_OWNER_HUB);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Answers one action of a screen of HONORS.
 * @param owner The hub, AWARDS or the CAREER CONSOLE.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no action, MOTECH_ERR_NOT_FOUND for another owner or row, or the status of the change.
 */
int G_MenuHonorsAction(int owner, const MwuiAction *action) {
    HonorsWish wish = HONORS_WISH_NONE;
    if (action == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (owner == HONORS_OWNER_HUB) {
        return hub_action(action);
    }
    const int status = Honors_Action(owner, action, &wish);
    if (status != MOTECH_OK || wish == HONORS_WISH_NONE) {
        return status;
    }
    if (wish == HONORS_WISH_LEAVE) {
        return UI_ScreenClose(owner);
    }
    G_BadgesNext();
    Honors_Enter(owner);
    return UI_ScreenRefresh(owner);
}
