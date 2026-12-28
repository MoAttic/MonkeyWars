/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controller Pak action handler of the menu router: screens 19 and 29.
 */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/status.h"
#include "ui/screens/pak_pages.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/**
 * Opens the page of a loaded player: the new game page, or for a Trials run what TrialsFlow_Enter opens.
 * @return The status of the screen.
 */
static int open_new_game(void)
{
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Enter() : UI_ScreenOpen(TITLE_OWNER_NEW_GAME);
}

/**
 * Opens the page of a player with no profile: character select, or for a Trials run the choice to go on with one.
 * @return The status of the page.
 */
static int open_unsaved(void)
{
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Enter() : G_MenuOpenCharacterSelect();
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
 * Tells whether a row of the menu or of the delete list is a player.
 * @param id Row id.
 * @return True for a player row.
 */
static bool pak_player_row(int id)
{
    return id >= PAK_ID_ROW && id < PAK_ID_ROW + PAK_PROFILES;
}

/**
 * Tells whether a press loads a player of the menu.
 * @param id Row id.
 * @return True for a player of the menu.
 */
static bool pak_loads_player(int id)
{
    return pak_player_row(id) && Pak_State()->page == PAK_PAGE_MENU && Pak_Can(id);
}

/** The play mode of a one player trial. */
static constexpr int PAK_MODE_ONE_PLAYER_TRIAL = 1;

/**
 * Finds the profile a loaded player goes to: that of the one player of a trial, whichever controller holds the pak, else that of
 * the controller of the pak.
 * @param state The pages.
 * @return The profile, 0 to PAK_SLOTS minus one.
 */
static int pak_seat(const PakState *state)
{
    if (state->trials)
        return 0;
    for (int i = 0; g_gameSettings.controllerMode == PAK_MODE_ONE_PLAYER_TRIAL && i < PAK_SLOTS; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1)
            return i;
    }
    return state->slot;
}

/**
 * Loads a player of the pak into the seat of its controller. A one player trial seats it first and asks whether to start a
 * new game or play its trials on. Else the pages close.
 * @param profile Zero based profile.
 * @return MOTECH_OK, or the first failing status.
 */
static int pak_load_player(int profile)
{
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    const PakState *state = Pak_State();
    Profile *player = &g_localPlayerProfiles[pak_seat(state)];
    static_assert(sizeof *player == sizeof record, "a card holds the profile record of the game");
    const int read = Pak_ProfileRead(profile, record);
    if (read != MOTECH_OK)
        return read;
    memcpy(player, record, sizeof *player);
    player->owner = (s8)profile;
    player->player = (s8)state->slot;
    return state->trials ? pak_leave(open_new_game) : Pak_Back();
}

/**
 * Tells whether a press leaves the pages of a trial with no player loaded.
 * @param id Row id.
 * @return True for Continue on the menu and for Continue Without Saving.
 */
static bool pak_goes_on(int id)
{
    const PakState *state = Pak_State();
    const bool from_menu = id == PAK_ID_CONTINUE && state->page == PAK_PAGE_MENU;
    const bool unsaved = id == PAK_ID_UNSAVED && state->page == PAK_PAGE_NOTICE;
    return state->trials && (from_menu || unsaved);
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
 * Lets go of the players of a pak that left its controller, so none is saved to the pak that took its place.
 * @param slot Zero based slot of the pak.
 */
static void pak_unload(int slot)
{
    for (size_t seat = 0; seat < PAK_SLOTS; ++seat) {
        Profile *player = &g_localPlayerProfiles[seat];
        if (player->player == slot && player->fresh == 0)
            player->player = -1;
    }
}

/**
 * Does an action of a page, and keeps a name or a question it opens to the controller that opened it.
 * @param action The action.
 * @param delta Plus or minus one for a turned row, zero for a press.
 * @return The status of the action.
 */
static int pak_act(const MwuiAction *action, int delta)
{
    PakState *state = Pak_State();
    const int plugs = state->plugs;
    const int status = Pak_Act(action->id, delta);
    if (state->plugs != plugs)
        pak_unload(state->slot);
    const bool one_seat = state->page == PAK_PAGE_NAME || state->page == PAK_PAGE_ASK;
    if (state->seat == PAK_ANY_SEAT && one_seat)
        state->seat = action->seat;
    return status;
}

/**
 * Takes a press. On the menu a press of another controller shows its pak first, and a press on a player goes no further, as
 * the row it was aimed at belongs to the other pak.
 * @param action The action.
 * @return The status of the press.
 */
static int pak_press(const MwuiAction *action)
{
    const PakState *state = Pak_State();
    if (state->page == PAK_PAGE_MENU && action->seat >= 0 && action->seat != state->slot) {
        const int shown = Pak_SeatShow(action->seat);
        if (shown != MOTECH_OK || pak_player_row(action->id))
            return shown;
    }
    if (pak_goes_on(action->id))
        return pak_leave(open_unsaved);
    Pak_Focus(action->id); /* a press of the pointer lands on a row the cursor was not on */
    if (pak_loads_player(action->id))
        return pak_load_player(action->id - PAK_ID_ROW);
    return pak_act(action, 0);
}

/**
 * Answers an action the page listens to.
 * @param owner Screen owner identifier, 19 or 29.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a row no page names, or the error of the card.
 */
static int pak_answer(int owner, const MwuiAction *action)
{
    switch (action->kind) {
    case MWUI_ACT_NONE:
        return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        if (action->id == 0) /* the pointer left every row: the page keeps the one it lit */
            return MOTECH_OK;
        Pak_Focus(action->id);
        return UI_ScreenRefresh(owner); /* the light behind the row follows the cursor */
    case MWUI_ACT_ACTIVATE:
        return pak_press(action);
    case MWUI_ACT_ADJUST:
        return pak_act(action, action->delta);
    case MWUI_ACT_BACK:
        return Pak_Back();
    case MWUI_ACT_LEVEL:
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_ERR_INVALID;
}

/**
 * Handles one declarative action of the Controller Pak pages. Back from the menu of a one player trial opens the players of
 * the Trial, which led here.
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
    const bool trials = Pak_State()->trials;
    const int status = pak_answer(owner, action);
    return trials && Pak_State()->finished && status == MOTECH_OK ? UI_ScreenOpen(TRIALS_OWNER_PLAYERS) : status;
}
