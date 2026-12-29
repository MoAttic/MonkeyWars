/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Seats the local players of a match or a Trial and opens the page that follows their count.
 */
#include "../MATCH/MATCH_INTERNAL.h"
#include <stdio.h>
#include <string.h>
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MENU_SEAM.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern void Frontend_PrepareCustomGame(void);

/** The play modes of the game settings that choose characters. */
enum { PLAY_MODE_CUSTOM = 0, PLAY_MODE_ONE_PLAYER_TRIAL = 1, PLAY_MODE_TWO_PLAYER_TRIAL = 2, PLAY_MODE_GAUNTLET = 3 };

/**
 * Counts the local players of the play mode in force.
 * @return 1 to 4, or 0 for a mode that chooses no character.
 */
static int mode_players(void) {
    switch (g_gameSettings.controllerMode) {
    case PLAY_MODE_CUSTOM:
        return Match_StateGet()->count.humans;
    case PLAY_MODE_ONE_PLAYER_TRIAL:
    case PLAY_MODE_GAUNTLET:
        return 1;
    case PLAY_MODE_TWO_PLAYER_TRIAL:
        return 2;
    case PLAY_MODE_TRIALS_GRAPH:
        return UI_SelectStateGet()->trial.count.humans + UI_SelectStateGet()->trial.count.bots;
    default:
        return 0;
    }
}

/**
 * Seats local players in the game settings, each with a profile.
 * @param players Number of local players.
 */
static void seat_players(int players) {
    for (int i = 0; i < players; i++) {
        Shared_PlayerSettingsRecord *slot = &g_gameSettings.playerSettings[i];

        slot->enabled = 1;
        slot->slot = i;
        if (g_localPlayerProfiles[i].player < 0) {
            Player_InitializeProfileSlot(i);
        }
    }
}

/** Frees every seat, those of the match before among them. */
static void clear_seats(void) {
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        Shared_PlayerSettingsRecord *slot = &g_gameSettings.playerSettings[i];

        slot->enabled = 0;
        slot->locked = 0;
        slot->watched = 0;
    }
}

int PlayerCount_Begin(Headcount count) {
    const HeadcountLimits limits = Headcount_MatchLimits();
    if (!Headcount_Fits(&limits, count) || count.humans > UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    Match_StateGet()->count = count;
    Frontend_PrepareCustomGame(); /* a trial played before leaves its own play mode, which has another page order */
    clear_seats();
    MatchOptions_DealBots(count.bots);
    if (count.humans > 0) {
        return G_MenuOpenPlayerSelect(count.humans, 0);
    }
    G_FrontendSetModeOne(2); /* as the loadouts leave it for the arena page */
    return UI_ScreenOpen(MATCH_SCREEN_SCENARIO);
}

int G_MenuOpenCharacterSelect(void) {
    const int players = mode_players();
    SelectionScreenState *menu;
    int status;

    if (players < 1 || players > UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    seat_players(players);
    if (g_characterSelectionMenu != 0) {
        Cache_FreeMemory(g_characterSelectionMenu);
        g_characterSelectionMenu = 0;
    }
    menu = Cache_AllocateMemory((s32)sizeof(SelectionScreenState));
    if (!menu) {
        return MOTECH_ERR_NOMEM;
    }
    memset(menu, 0, sizeof *menu);
    menu->phase = 3;
    for (int i = 0; i < UI_SELECT_PLAYERS; i++) {
        const s32 kind = Menu_FirstKind(i);
        menu->players[i].kind = kind;
        menu->players[i].selectionState = i < players ? 1 : 0;
        menu->players[i].choice = 0;
        if (i < players) {
            status = Menu_LoadCharacterPreview(&menu->players[i], i);
            if (status != MOTECH_OK) {
                (void)fprintf(stderr, "character select: no preview model for character %d of player %d: status %d\n",
                              (int)kind, i + 1, status);
                Cache_FreeMemory(menu);
                return status;
            }
        }
    }
    g_characterSelectionMenu = menu;
    memset(UI_SelectStateGet()->cursor, 0, sizeof UI_SelectStateGet()->cursor); /* every cursor starts on its character */
    UI_SelectStateGet()->ring = (UI_SelectRing){0}; /* and the ring follows the cursors anew */
    G_FrontendSetModeOne(1);
    return UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
}
