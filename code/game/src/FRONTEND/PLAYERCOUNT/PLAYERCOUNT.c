/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Readies a match for its count, and seats the players of a match or a Trial on character select.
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
#include "PORT/TEAM_ASSIGN.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/screens/team_look.h"
#include "ui/ui_screen.h"

extern void Frontend_PrepareCustomGame(void);

/** The play modes of the game settings that choose characters. */
enum { PLAY_MODE_CUSTOM = 0, PLAY_MODE_ONE_PLAYER_TRIAL = 1, PLAY_MODE_TWO_PLAYER_TRIAL = 2, PLAY_MODE_GAUNTLET = 3 };

/**
 * Counts the fighters of the play mode in force that no join request holds: the people, and the bot of a Trial.
 * @return 0 to UI_SELECT_PLAYERS, 0 for a match of bots alone and for a mode that chooses no character.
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
        slot->slot = (u8)i;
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
    if (!Headcount_Fits(&Headcount_Choice()->limits, count) || count.humans > UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    Match_StateGet()->count = count;
    Frontend_PrepareCustomGame(); /* a trial played before leaves its own play mode, which has another page order */
    clear_seats();
    MatchOptions_DealBots(count.bots);
    G_TeamsClear();
    G_FrontendSetModeOne(2); /* the map page stands on its own */
    return MOTECH_OK;
}

/**
 * Counts the teams a match may be split over: the four of the cartridge, and in a mode of code/modes one for each fighter when there
 * are more.
 * @param fighters How many fight.
 * @return The teams.
 */
static int team_choices(int fighters) {
    const MatchState *state = Match_StateGet();
    const bool listed = state->category == MATCH_CATEGORY_PACK && state->kind[state->kind_chosen].type >= MODES_KIND_FIRST;
    const bool own = state->extra.title || listed;
    return own && fighters > TEAM_LOOK_CARTRIDGE ? fighters : TEAM_LOOK_CARTRIDGE;
}

/** Tells whether the character a bot was dealt is one the page offers. */
static bool bot_offered(s32 id, const bool open[UI_SELECT_ROSTER]) {
    return id >= PACK_CHARACTER_FIRST ? Menu_PackShow(id - PACK_CHARACTER_FIRST) == TRIALS_SHOW_OPEN : open[Key_FindKeyIndex(id)];
}

/**
 * Seats the bots of a match after its people, each on the character and the level it was dealt. A character the page does not offer
 * gives way to the next one on the roster that it does.
 * @param menu The page, its people seated.
 * @param people How many they are.
 */
static void seat_bots(SelectionScreenState *menu, int people) {
    bool open[UI_SELECT_ROSTER];
    Menu_OpenCharacters(open);
    for (int request = 0, fighter = people; request < JOIN_REQUESTS && fighter < COM_SEAT_MAX; request++) {
        const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[request];
        if (entry->id < 0) {
            continue;
        }
        const bool offered = bot_offered(entry->id, open);
        int row = entry->id >= PACK_CHARACTER_FIRST ? 0 : Key_FindKeyIndex(entry->id);
        for (int i = 0; !offered && i < UI_SELECT_ROSTER && !open[row]; i++) {
            row = (row + 1) % UI_SELECT_ROSTER;
        }
        const bool pack = offered && entry->id >= PACK_CHARACTER_FIRST;
        const s32 kind = pack ? MENU_KIND_PACK + entry->id : g_frontendKeyEntries[row].key;
        const s32 id = pack ? entry->id : g_frontendKeyEntries[row].characterIndex;
        SelectionScreenPlayer *bot = &menu->players[fighter++];
        *bot = (SelectionScreenPlayer){.kind = kind, .selectionState = 1, .bot = true, .leveled = true, .wanted = entry->variant,
                                       .request = request};
        bot->level = Join_PlaysTier(id, entry->variant) ? entry->variant : UI_SELECT_LEVELS - 1;
    }
}

/**
 * Stands every seated fighter on its character and on one of the first two teams, until somebody chooses others.
 * @param menu The page, its fighters seated.
 * @return MOTECH_OK or the refusal of a preview, which is reported.
 */
static int stand_fighters(SelectionScreenState *menu) {
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        if (menu->players[i].selectionState == 0) {
            continue;
        }
        menu->players[i].team = i % 2;
        const int status = Menu_LoadCharacterPreview(&menu->players[i], i);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "character select: no preview model for character %d of fighter %d: status %d\n",
                          (int)menu->players[i].kind, i + 1, status);
            return status;
        }
    }
    return MOTECH_OK;
}

int G_MenuOpenCharacterSelect(void) {
    const int players = mode_players();
    SelectionScreenState *menu;

    const bool match = g_gameSettings.controllerMode == PLAY_MODE_CUSTOM;
    const int fighters = match ? players + Join_CountUsedSlots() : players;
    if (fighters < 1 || players > UI_SELECT_PLAYERS) {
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
        menu->players[i].kind = Menu_FirstKind(i);
        menu->players[i].selectionState = i < players ? 1 : 0;
        menu->players[i].bot = i < players && Menu_SeatIsBot(i);
    }
    if (match) {
        seat_bots(menu, players);
    }
    menu->teams = match && Match_HasSides(Match_StateGet()) ? team_choices(fighters) : 0;
    const int stood = stand_fighters(menu);
    if (stood != MOTECH_OK) {
        Cache_FreeMemory(menu);
        return stood;
    }
    g_characterSelectionMenu = menu;
    memset(UI_SelectStateGet()->cursor, 0, sizeof UI_SelectStateGet()->cursor); /* every cursor starts on its character */
    UI_SelectStateGet()->ring = (UI_SelectRing){0}; /* and the ring follows the cursors anew */
    memset(UI_SelectStateGet()->plates, 0, sizeof UI_SelectStateGet()->plates); /* and no bay has slid yet */
    Menu_AssignPicks();
    G_FrontendSetModeOne(1);
    return UI_ScreenOpen(UI_SELECT_OWNER_CHARACTER);
}
