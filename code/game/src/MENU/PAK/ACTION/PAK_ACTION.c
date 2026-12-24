/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak action handler of the menu router: screens 19 and 29.
 */
#include "PORT/MENU_SEAM.H"

#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

/**
 * Leaves the pages of a one player trial for character select. The slot list opens again when character select refuses.
 * @return MOTECH_OK or the first failing status.
 */
static int pak_continue(void)
{
    const int closed = UI_ScreenClose(PAK_OWNER_PAGES);
    if (closed != MOTECH_OK)
        return closed;
    const int opened = G_MenuOpenCharacterSelect();
    if (opened == MOTECH_OK) {
        Pak_Begin();
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(PAK_OWNER_PAGES);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Handles one declarative action of the Controller Pak pages.
 * @param owner Screen owner identifier, 19 or 29.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for another owner or a row no page names, or the error of the card.
 */
int G_MenuPakAction(int owner, const MwuiAction *action)
{
    if (!action)
        return MOTECH_ERR_INVALID;
    if (owner != PAK_OWNER_PAGES && owner != PAK_OWNER_DIALOG)
        return MOTECH_ERR_NOT_FOUND;
    switch (action->kind) {
    case MWUI_ACT_NONE:
        return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        Pak_State()->focus = action->id;
        return MOTECH_OK;
    case MWUI_ACT_ACTIVATE:
        if (action->id == PAK_ID_CONTINUE && Pak_State()->trials && Pak_State()->page == PAK_PAGE_SLOTS)
            return pak_continue();
        return Pak_Act(action->id, 0);
    case MWUI_ACT_ADJUST:
        return Pak_Act(action->id, action->delta);
    case MWUI_ACT_BACK:
        return Pak_Back();
    case MWUI_ACT_LEVEL:
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_ERR_INVALID;
}
