/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The action handlers of the menu router for the paks: Player Select, screen 19, and Content Options.
 */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "PORT/PLAYER_STORE.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/status.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/player_select.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/** The play modes of a match and of a one player trial. */
static constexpr int PAK_MODE_MATCH = 0, PAK_MODE_ONE_PLAYER_TRIAL = 1;

/** The profiles of the game, one for each local player. */
static constexpr int PAK_PROFILE_SEATS = sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0];

int G_MenuOpenPlayerSelect(int players) {
    if (players > PAK_PROFILE_SEATS) {
        return MOTECH_ERR_INVALID;
    }
    const int begun = PlayerSelect_Begin(players);
    return begun != MOTECH_OK ? begun : UI_ScreenOpen(PLAYER_SELECT_OWNER);
}

/**
 * Opens the page that follows Player Select. A match goes on to its mode page. A Trials run opens what TrialsFlow_Enter does. A saved
 * player of a one player trial is asked whether to start a new game or play the trials on. Anyone else goes to character select.
 * @param saved True when the first player is on a pak.
 * @return The status of the page.
 */
static int open_next(bool saved) {
    if (g_gameSettings.controllerMode == PAK_MODE_MATCH) {
        return UI_ScreenOpen(MATCH_SCREEN_MODE);
    }
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return TrialsFlow_Enter();
    }
    const bool asks = saved && g_gameSettings.controllerMode == PAK_MODE_ONE_PLAYER_TRIAL;
    return asks ? UI_ScreenOpen(TITLE_OWNER_NEW_GAME) : G_MenuOpenCharacterSelect();
}

/**
 * Leaves the page for the humans and bots before it, whose count stands.
 * @return MOTECH_OK or the first failing status.
 */
static int go_back(void) {
    const int closed = UI_ScreenClose(PLAYER_SELECT_OWNER);
    return closed != MOTECH_OK ? closed : G_PlayerFlowReturn();
}

/**
 * Leaves the page once every player is ready. The page starts over when the next one refuses.
 * @return MOTECH_OK or the first failing status.
 */
static int go_on(void) {
    const PlayerSelectState *state = PlayerSelect_State();
    const int players = state->players;
    const bool saved = state->panel[0].pick != PLAYER_PICK_GUEST;
    const int closed = UI_ScreenClose(PLAYER_SELECT_OWNER);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open_next(saved);
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = G_MenuOpenPlayerSelect(players);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Seats the pick of a player: a player of the pak with the way back to its place, or a guest, who has no pak to go back to.
 * @param player Zero based player.
 * @param pick A place of the pak or PLAYER_PICK_GUEST.
 * @return MOTECH_OK, or the error of the store.
 */
static int seat_pick(int player, int pick) {
    if (pick == PLAYER_PICK_GUEST) {
        g_localPlayerProfiles[player].player = -1;
        return MOTECH_OK;
    }
    return PlayerStore_Load(player, PlayerSelect_State()->panel[player].slot, pick);
}

int G_MenuPlayerSelectAnswer(const PlayerSelectAnswer *answer) {
    switch (answer->wish) {
    case PLAYER_WISH_LEAVE:
        return go_back();
    case PLAYER_WISH_PICK:
        if (seat_pick(answer->player, answer->pick) != MOTECH_OK) {
            PlayerSelect_Refuse(answer->player, "NOT LOADED");
            break;
        }
        PlayerSelect_Ready(answer->player, answer->pick);
        if (PlayerSelect_State()->players == 1) {
            return go_on(); /* one player has nobody to wait for */
        }
        break;
    case PLAYER_WISH_CONTINUE:
        return go_on();
    case PLAYER_WISH_NOTHING:
        break;
    }
    return UI_ScreenRefresh(PLAYER_SELECT_OWNER);
}

int G_MenuPakAction(int owner, const MwuiAction *action) {
    PlayerSelectAnswer answer;
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (owner != PLAYER_SELECT_OWNER) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int status = PlayerSelect_Act(action, &answer);
    if (status != MOTECH_OK || action->kind == MWUI_ACT_NONE) {
        return status;
    }
    return G_MenuPlayerSelectAnswer(&answer);
}

/**
 * Has a seated player follow a change of its place on the pak. One with a new name keeps the seat under that name, so the progress
 * still goes to the place. One who was deleted is saved to no pak.
 * @param profile The profile.
 */
static void follow_place(Profile *profile) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    if (Pak_PlayerRead(profile->player, profile->owner, record) != MOTECH_OK) {
        profile->player = -1;
        return;
    }
    static_assert(sizeof profile->name == COM_PAKNAME_BYTES, "the name opens the record of a player");
    memcpy(profile->name, record, sizeof profile->name);
}

/** Has every seated player follow what Content Options did with the pak. A player loaded from a pak that left is saved to no other. */
static void follow_pak(void) {
    const unsigned swapped = Content_TakeSwapped(), edited = Content_TakeEdited();
    for (int seat = 0; seat < PAK_PROFILE_SEATS; seat++) {
        Profile *profile = &g_localPlayerProfiles[seat];
        if (profile->player < 0 || profile->fresh != 0) {
            continue;
        }
        if (((swapped >> (unsigned)profile->player) & 1u) != 0) {
            profile->player = -1;
        } else if (((edited >> (unsigned)profile->owner) & 1u) != 0) {
            follow_place(profile);
        }
    }
}

int G_MenuContentAction(const MwuiAction *action) {
    const int status = Content_Action(action);
    follow_pak();
    return status;
}

int G_MenuContentKeys(void) {
    const int status = Content_Keys();
    follow_pak();
    return status;
}
