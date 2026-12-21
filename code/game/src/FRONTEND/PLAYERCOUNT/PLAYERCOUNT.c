/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Player count state of the multiplayer player count screen (screen 26).
 */
#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/ui_screen.h"

extern s32 Control_IsControllerConnected(s32);
extern int Control_CountConnectedControllers(void);

/**
 * Steps the player count of screen 26 and refreshes the screen.
 * @param delta Plus or minus one, or zero to advance and wrap as an accept does.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_Step(int delta) {
    MatchState *match = Match_StateGet();
    int limit = Control_CountConnectedControllers();

    if (delta == 0) {
        if (match->players < limit && Control_IsControllerConnected(match->players) == 1) {
            match->players++;
        } else {
            match->players = 1;
        }
    } else if (delta > 0) {
        if (match->players < limit && Control_IsControllerConnected(match->players) == 1) {
            match->players++;
        }
    } else if (match->players > 1) {
        match->players--;
    }
    int status = Match_CuePlay(MATCH_CUE_COUNT_STEP);
    if (status != MOTECH_OK) {
        return status;
    }
    return UI_ScreenRefresh(MATCH_SCREEN_PLAYERS);
}

/**
 * Seats the chosen number of local players in the game settings.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int PlayerCount_Confirm(void) {
    const MatchState *match = Match_StateGet();

    for (int i = 0; i < match->players; i++) {
        Shared_PlayerSettingsRecord *slot = &g_gameSettings.playerSettings[i];

        slot->enabled = 1;
        slot->slot = i;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
    }
    return MOTECH_OK;
}
