/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Player count state of the multiplayer player count screen (screen 26).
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
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "PORT/MENU_SEAM.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern s32 Control_IsControllerConnected(s32);
extern int Control_CountConnectedControllers(void);
extern void Frontend_PrepareCustomGame(void);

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

/** The play modes of the game settings that choose characters. */
enum { PLAY_MODE_CUSTOM = 0, PLAY_MODE_ONE_PLAYER_TRIAL = 1, PLAY_MODE_TWO_PLAYER_TRIAL = 2, PLAY_MODE_GAUNTLET = 3 };

/**
 * Counts the local players of the play mode in force.
 * @return 1 to 4, or 0 for a mode that chooses no character.
 */
static int mode_players(void) {
    switch (g_gameSettings.controllerMode) {
    case PLAY_MODE_CUSTOM:
        return Match_StateGet()->players;
    case PLAY_MODE_ONE_PLAYER_TRIAL:
    case PLAY_MODE_GAUNTLET:
        return 1;
    case PLAY_MODE_TWO_PLAYER_TRIAL:
        return 2;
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

int PlayerCount_OpenCharacterSelect(int players) {
    if (players < 1 || players > UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    Match_StateGet()->players = players;
    Frontend_PrepareCustomGame(); /* a trial played before leaves its own play mode, which has another page order */
    return G_MenuOpenCharacterSelect();
}

int G_MenuOpenCharacterSelect(void) {
    const int players = mode_players();
    UI_SelectState *ui = UI_SelectStateGet();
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
        const s32 kind = (s32)((u32 *)g_characterSelectionMenuEntries)[i * 9];
        const s32 character = Key_GetCharacterPreviewModel(kind);
        const u8 *name = joinTeamName(Key_FindKeyIndex(character));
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
        (void)snprintf(ui->character_name[i], UI_SELECT_TEXT, "%s", name ? (const char *)name : "");
        (void)snprintf(ui->character_phase[i], UI_SELECT_TEXT, i < players ? "Choose" : "");
        ui->ready[i] = 0.0f;
    }
    g_characterSelectionMenu = menu;
    G_FrontendSetModeOne(1);
    return UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
}
