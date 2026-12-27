/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak action handler of the menu router: screens 19 and 29.
 */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/**
 * Opens the new game page.
 * @return The status of the screen.
 */
static int open_new_game(void)
{
    return UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
}

/**
 * Leaves the pages of a one player trial for the next page. The page opens again when the next one refuses.
 * @param next Opens the next page.
 * @return MOTECH_OK or the first failing status.
 */
static int pak_leave(int (*next)(void))
{
    const int closed = UI_ScreenClose(PAK_OWNER_PAGES);
    if (closed != MOTECH_OK)
        return closed;
    const int opened = next();
    if (opened == MOTECH_OK) {
        Pak_Begin();
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(PAK_OWNER_PAGES);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Tells whether a press loads the player of the slot shown into a one player trial.
 * @param id Row id.
 * @return True for LOAD, and for the slot itself, while the slot holds a player. Any other row is an action of the page.
 */
static bool pak_loads_player(int id)
{
    const bool names_player = id == PAK_ID_LOAD || id == PAK_ID_SLOT;
    return Pak_State()->page == PAK_PAGE_CARD && names_player && Pak_Can(PAK_ID_LOAD);
}

/**
 * Loads a player of the card into the first seat, the one that plays the trial, and asks whether to start a new game or play
 * its trials on.
 * @param profile Zero based profile.
 * @return MOTECH_OK, or the first failing status.
 */
static int pak_load_player(int profile)
{
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    Profile *player = &g_localPlayerProfiles[0];
    static_assert(sizeof *player == sizeof record, "a card holds the profile record of the game");
    const int read = Pak_ProfileRead(profile, record);
    if (read != MOTECH_OK)
        return read;
    memcpy(player, record, sizeof *player);
    player->owner = (s8)profile;
    player->player = (s8)Pak_State()->slot;
    Pak_Tick(profile);
    return pak_leave(open_new_game);
}

/**
 * Tells whether an action comes from a controller the page listens to.
 * @param action The action.
 * @return False for another controller while a name or a question is up.
 */
static bool pak_hears(const MwuiAction *action)
{
    const PakState *state = Pak_State();
    return state->seat == PAK_ANY_SEAT || state->seat == action->seat;
}

/**
 * Does an action of a page, and keeps a name or a question it opens to the controller that opened it.
 * @param action The action.
 * @param delta Plus or minus one for a turned row, zero for a press.
 * @return The status of the action.
 */
static int pak_act(const MwuiAction *action, int delta)
{
    const int status = Pak_Act(action->id, delta);
    PakState *state = Pak_State();
    const bool one_seat = state->page == PAK_PAGE_NAME || state->page == PAK_PAGE_ASK;
    if (state->seat == PAK_ANY_SEAT && one_seat)
        state->seat = action->seat;
    return status;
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
    if (!pak_hears(action))
        return MOTECH_OK;
    switch (action->kind) {
    case MWUI_ACT_NONE:
        return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        if (action->id == 0) /* the pointer left every row: the page keeps the one it lit */
            return MOTECH_OK;
        Pak_Focus(action->id);
        return UI_ScreenRefresh(owner); /* the light behind the row follows the cursor */
    case MWUI_ACT_ACTIVATE:
        if (action->id == PAK_ID_CONTINUE && Pak_State()->trials && Pak_State()->page == PAK_PAGE_CARD)
            return pak_leave(G_MenuOpenCharacterSelect);
        Pak_Focus(action->id); /* a press of the pointer lands on a row the cursor was not on */
        if (pak_loads_player(action->id))
            return pak_load_player(Pak_State()->profile);
        return pak_act(action, 0);
    case MWUI_ACT_ADJUST:
        return pak_act(action, action->delta);
    case MWUI_ACT_BACK:
        return Pak_Back();
    case MWUI_ACT_LEVEL:
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_ERR_INVALID;
}
