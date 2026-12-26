/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bridge between the records of the game and the match of a mode. See PORT/GAMEMODE_BRIDGE.H.
 */
#include "COMMON/ACTIVE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "modes/mode_host.h"
#include "modes/modes.h"

extern void Playerai_EndRound(void *roundContext);
extern s32 Playerai_CountActivePlayers(char *object);

/** The rows of the team scores, and the rank of a seat without a team. A team past the rows shows the score of its seat. */
enum {
    BRIDGE_TEAM_ROWS = sizeof g_gameSettings.counters.scores / sizeof g_gameSettings.counters.scores[0],
    BRIDGE_NO_TEAM = 0xFF
};
static_assert(MODE_HOST_SEATS < BRIDGE_NO_TEAM, "every team of a match has a rank");

static_assert(sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0] == MODE_HOST_SEATS,
              "a seat of the match is a player settings record");
static_assert(TEAM_ASSIGN_NONE == MOTECH_GAME_TEAM_NONE, "one value names no team");

static ModeHost s_host;

/**
 * Gives the seat of a player.
 * @param player The player.
 * @return The place of its record in the settings.
 */
static uint32_t seat_of(const SharedPlayer *player) {
    return (uint32_t)(player->record - g_gameSettings.playerSettings);
}

/** Copies the score and the clock of the match into the records that the display and the results read. */
static void show_match(void) {
    CGameStatus *status = &g_gameSettings.counters;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled != 1) {
            continue;
        }
        ModeHostDisplay show;
        const int code = ModeHost_Display(&s_host, i, &show);
        if (code != MOTECH_OK) {
            G_Fatal("game mode %s: no display for seat %u, status %d", s_host.match.mode->id, i, code);
        }
        record->score = (s16)show.score;
        if (s_host.seats[i].team < BRIDGE_TEAM_ROWS) {
            status->scores[s_host.seats[i].team] = show.score;
        }
        status->timeLimit = show.time;
    }
}

/**
 * Starts the match of a mode.
 * @param kind g_currentResultMode.kind.
 */
void G_GameModeStart(int kind) {
    const MoTechGameModeDef *mode = Modes_OfKind(kind);
    if (mode == nullptr) {
        s_host = (ModeHost){0};
        return;
    }
    ModeHostSetup setup = {.mode = mode,
                           .values = Modes_Values(kind),
                           .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
                           .teams = G_TeamsCount(),
                           .seed = G_PinnedSeed()};
    if (setup.teams > 0) {
        Random_StartTeamMatch();
    } else {
        Random_StartIndividualMatch();
    }
    g_gameSettings.counters.mode = 0; /* the frag limit of the cartridge does not count */
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        setup.seated[i] = record->enabled == 1;
        setup.team[i] = G_TeamOfSeat(i);
        if (setup.seated[i]) {
            record->rank = setup.team[i] == TEAM_ASSIGN_NONE ? BRIDGE_NO_TEAM : (u8)setup.team[i];
        }
    }
    const int code = ModeHost_Start(&s_host, &setup);
    if (code != MOTECH_OK) {
        G_Fatal("game mode %s: the match did not start, status %d", mode->id, code);
    }
    show_match();
}

/**
 * Reads what the match has to know of every seat. A player in the world has health. The game notes who caused a fall that it
 * counted, and a fall it did not count has no cause.
 * @param world The players.
 * @param seats Receives the seats.
 */
static void see_seats(const CPlayerPool *world, ModeHostSeat seats[MODE_HOST_SEATS]) {
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        seats[i] = (ModeHostSeat){.seated = g_gameSettings.playerSettings[i].enabled == 1,
                                  .credited = MOTECH_GAME_SEAT_NONE};
    }
    for (const SharedPlayer *player = world->m_ActiveList.head; player != nullptr; player = player->next) {
        ModeHostSeat *seat = &seats[seat_of(player)];
        seat->standing = player->health > 0;
        if (player->record->counted && player->lastKiller != nullptr) {
            seat->credited = seat_of(player->lastKiller);
        }
    }
}

/**
 * Runs the match of a mode for one frame.
 * @param world The players of the match.
 * @return True when a mode decides the match.
 */
bool G_GameModeFrame(CPlayerPool *world) {
    if (s_host.match.mode == nullptr) {
        return false;
    }
    if (!ModeHost_Runs(&s_host) || g_gameSettings.counters.elapsed != 0 || g_gameSettings.local == 0) {
        return true;
    }
    if (Runner_TakeRoundEnd(RUNNER_END_TIME_UP) || Runner_TakeRoundEnd(RUNNER_END_WIN)) {
        Playerai_EndRound(world);
        return true;
    }
    if (Menu_CountLiveNodes(&g_gameSession.match.messages.list.head) != 0 || g_gameSession.clockPaused != 0 ||
        Playerai_CountActivePlayers((char *)world) == 0) {
        return true;
    }
    ModeHostSeat seats[MODE_HOST_SEATS];
    see_seats(world, seats);
    const int code = ModeHost_Frame(&s_host, seats, g_frameElapsedTime);
    if (code != MOTECH_OK) {
        G_Fatal("game mode %s: the match stopped, status %d", s_host.match.mode->id, code);
    }
    show_match();
    if (!ModeHost_Runs(&s_host)) {
        Playerai_EndRound(world);
        return true;
    }
    SharedPlayer *next = nullptr;
    for (SharedPlayer *player = world->m_ActiveList.head; player != nullptr; player = next) {
        next = player->next; /* a placed player may move in the list */
        if ((s_host.enter & 1u << seat_of(player)) != 0) {
            Player_PlacePlayerForRound(player);
        }
    }
    return true;
}

/**
 * Tells whether a player may be placed in the world.
 * @param player The player.
 * @return False while a mode refuses it.
 */
bool G_GameModeMayEnter(const SharedPlayer *player) {
    return !ModeHost_Runs(&s_host) || ModeHost_MayEnter(&s_host, seat_of(player));
}
