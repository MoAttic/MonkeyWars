/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The action handlers of the menu router for the paks: Player Select, screen 19, and Content Options.
 */
#include <string.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/status.h"
#include "ui/screens/content_screen.h"
#include "ui/screens/player_select.h"
#include "ui/screens/title_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

/** The play modes of a match and of a one player trial. */
static constexpr int PAK_MODE_MATCH = 0, PAK_MODE_ONE_PLAYER_TRIAL = 1;

/** The profiles of the game, one for each local player. */
static constexpr int PAK_PROFILE_SEATS = sizeof g_localPlayerProfiles / sizeof g_localPlayerProfiles[0];

int G_MenuOpenPlayerSelect(int players, int slot) {
    if (players > PAK_PROFILE_SEATS) {
        return MOTECH_ERR_INVALID;
    }
    const int begun = PlayerSelect_Begin(players, slot);
    return begun != MOTECH_OK ? begun : UI_ScreenOpen(PLAYER_SELECT_OWNER);
}

/**
 * Opens the page that follows Player Select. A Trials run opens what TrialsFlow_Enter does. A saved player of a one player trial
 * is asked whether to start a new game or play the trials on. Anyone else goes to character select.
 * @param saved True when the first player is on a pak.
 * @return The status of the page.
 */
static int open_next(bool saved) {
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return TrialsFlow_Enter();
    }
    const bool asks = saved && g_gameSettings.controllerMode == PAK_MODE_ONE_PLAYER_TRIAL;
    return asks ? UI_ScreenOpen(TITLE_OWNER_NEW_GAME) : G_MenuOpenCharacterSelect();
}

/**
 * Leaves the page for the one before. A Trial leaves no page under this one, so its humans and bots open again.
 * @return MOTECH_OK or the first failing status.
 */
static int go_back(void) {
    const int closed = UI_ScreenClose(PLAYER_SELECT_OWNER);
    const bool trial = g_gameSettings.controllerMode != PAK_MODE_MATCH;
    return closed == MOTECH_OK && trial ? UI_ScreenOpen(TRIALS_OWNER_PLAYERS) : closed;
}

/**
 * Leaves the page once every player is ready. The page starts over when the next one refuses.
 * @return MOTECH_OK or the first failing status.
 */
static int go_on(void) {
    const PlayerSelectState *state = PlayerSelect_State();
    const int players = state->players, slot = state->panel[0].slot;
    const bool saved = state->panel[0].pick != PLAYER_PICK_GUEST;
    const int closed = UI_ScreenClose(PLAYER_SELECT_OWNER);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open_next(saved);
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = G_MenuOpenPlayerSelect(players, slot);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Seats the pick of a player: a player of the pak with the way back to its place, or a guest, who has no pak to go back to.
 * @param player Zero based player.
 * @param pick A place of the pak or PLAYER_PICK_GUEST.
 * @return MOTECH_OK, or the error of the pak.
 */
static int seat_pick(int player, int pick) {
    uint8_t record[IN_PAKFMT_PROFILE_BYTES];
    const int slot = PlayerSelect_State()->panel[player].slot;
    Profile *profile = &g_localPlayerProfiles[player];
    static_assert(sizeof *profile == sizeof record, "a card holds the profile record of the game");
    if (pick == PLAYER_PICK_GUEST) {
        profile->player = -1;
        return MOTECH_OK;
    }
    const int read = Pak_PlayerRead(slot, pick, record);
    if (read != MOTECH_OK) {
        return read;
    }
    memcpy(profile, record, sizeof *profile);
    profile->owner = (s8)pick;
    profile->player = (s8)slot;
    return MOTECH_OK;
}

int G_MenuPlayerSelectAnswer(const PlayerSelectAnswer *answer) {
    switch (answer->wish) {
    case PLAYER_WISH_LEAVE:
        return go_back();
    case PLAYER_WISH_PICK:
        if (seat_pick(answer->player, answer->pick) != MOTECH_OK) {
            PlayerSelect_Refuse(answer->player, "COULD NOT BE LOADED");
            break;
        }
        PlayerSelect_Ready(answer->player, answer->pick);
        if (PlayerSelect_AllReady()) {
            return go_on();
        }
        break;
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

int G_MenuContentAction(const MwuiAction *action) {
    const int status = Content_Action(action);
    const unsigned swapped = Content_TakeSwapped();
    /* A player loaded from a pak that left its controller is saved to no other. */
    for (int seat = 0; seat < PAK_PROFILE_SEATS; seat++) {
        Profile *profile = &g_localPlayerProfiles[seat];
        if (profile->player >= 0 && profile->fresh == 0 && ((swapped >> (unsigned)profile->player) & 1u) != 0) {
            profile->player = -1;
        }
    }
    return status;
}
