/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bridge between the records of the game and the match of a mode. See PORT/GAMEMODE_BRIDGE.H.
 */
#include <stdio.h>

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
#include "PORT/MATCH_ROLES.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "modes/mode_arrow.h"
#include "modes/mode_state.h"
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

/**
 * Gives the seat of a player.
 * @param player The player.
 * @return The place of its record in the settings.
 */
static uint32_t seat_of(const SharedPlayer *player) {
    return (uint32_t)(player->record - g_gameSettings.playerSettings);
}

/**
 * Tells whether the match has teams, chosen before it or given by the mode.
 * @return True when any seat has one.
 */
static bool has_teams(void) {
    bool teams = false;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        teams = teams || g_mode_host.seats[i].team != MOTECH_GAME_TEAM_NONE;
    }
    return teams;
}

/** Copies the teams, the score and the clock of the match into the records that the game reads. */
static void show_match(void) {
    CGameStatus *status = &g_gameSettings.counters;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        if (record->enabled != 1) {
            continue;
        }
        ModeHostDisplay show;
        const int code = ModeHost_Display(&g_mode_host, i, &show);
        if (code != MOTECH_OK) {
            G_Fatal("game mode %s: no display for seat %u, status %d", g_mode_host.match.mode->id, i, code);
        }
        /* A round that is over gives each seat back the team it began with, and the results name that one. */
        const MoTechGameSeat *seat = &g_mode_host.seats[i];
        const uint32_t team = g_mode_host.match.phase == MOTECH_GAME_PHASE_PLAY ? seat->team : seat->home_team;
        record->rank = team == MOTECH_GAME_TEAM_NONE ? BRIDGE_NO_TEAM : (u8)team;
        record->score = (s16)show.score;
        if (team < BRIDGE_TEAM_ROWS) {
            status->scores[team] = show.score;
        }
        status->timeLimit = show.time;
    }
}

/**
 * Seats the fighters with the teams of the menu. A match from the console seats fighters that the menu never saw, and then the
 * match has no chosen teams.
 * @param setup Receives the seats and teams.
 */
static void choose_teams(ModeHostSetup *setup) {
    bool chosen = true;
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        setup->seated[i] = g_gameSettings.playerSettings[i].enabled == 1;
        setup->team[i] = G_TeamOfSeat(i);
        const bool placed = !setup->seated[i] || setup->team[i] != TEAM_ASSIGN_NONE;
        chosen = chosen && placed;
    }
    setup->teams = chosen ? G_TeamsCount() : 0;
    for (uint32_t i = 0; !chosen && i < MODE_HOST_SEATS; i++) {
        setup->team[i] = MOTECH_GAME_TEAM_NONE;
    }
}

/**
 * Starts the match of a match type of the cartridge. Its limits come from the counters.
 * @param kind g_currentResultMode.kind.
 */
static void start_cartridge(int kind) {
    const MoTechGameModeDef *mode = Modes_Cartridge(kind);
    if (mode == nullptr) {
        G_Fatal("stage start: no mode has the number %d", kind);
    }
    g_mode_host = (ModeHost){0};
    Random_BeginMatch((mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0, Modes_GoalOf(kind) == MODES_GOAL_FRAGS);
    G_RolesStart(kind);
}

/**
 * Starts the match of a mode.
 * @param kind g_currentResultMode.kind.
 */
void G_GameModeStart(int kind) {
    const MoTechGameModeDef *mode = Modes_OfKind(kind);
    if (mode == nullptr) {
        start_cartridge(kind);
        return;
    }
    G_RolesStart(kind);
    ModeHostSetup setup = {.mode = mode,
                           .values = Modes_Values(kind),
                           .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
                           .seed = G_PinnedSeed()};
    choose_teams(&setup);
    const int code = ModeHost_Start(&g_mode_host, &setup);
    if (code != MOTECH_OK) {
        G_Fatal("game mode %s: the match did not start, status %d", mode->id, code);
    }
    ModeArrow_Reset();
    Random_BeginMatch(has_teams(), false); /* the frag limit of the cartridge does not count */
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
                                  .reaches = MODE_HOST_NOTHING,
                                  .credited = MOTECH_GAME_SEAT_NONE};
    }
    for (const SharedPlayer *player = world->m_ActiveList.head; player != nullptr; player = player->next) {
        ModeHostSeat *seat = &seats[seat_of(player)];
        seat->standing = player->health > 0;
        seat->reaches = ModeArrow_Reaches(player) ? (uint32_t)MODE_ARROW_OBJECT : MODE_HOST_NOTHING;
        if (player->record->counted && player->lastKiller != nullptr) {
            seat->credited = seat_of(player->lastKiller);
        }
    }
}

/**
 * Finds the player of a seat.
 * @param world The players.
 * @param seat The seat.
 * @return The player, or nullptr for a seat that has none in the world.
 */
static SharedPlayer *player_of(const CPlayerPool *world, uint32_t seat) {
    SharedPlayer *player = world->m_ActiveList.head;
    while (player != nullptr && seat_of(player) != seat) {
        player = player->next;
    }
    return player;
}

/**
 * Carries out one effect of a mode.
 * @param world The players.
 * @param effect The effect.
 */
static void carry_out(const CPlayerPool *world, const MoTechGameEffect *effect) {
    SharedPlayer *player = nullptr;
    switch (effect->kind) {
    case MOTECH_GAME_EFFECT_RESPAWN:
        player = player_of(world, effect->seat);
        if (player != nullptr) {
            Player_PlacePlayerForRound(player);
        }
        break;
    /* The game asks G_GameModeWeapon whenever it hands out a weapon. */
    case MOTECH_GAME_EFFECT_LOADOUT:
    /* follow_arrow reads the object itself, which also holds what the match start did. */
    case MOTECH_GAME_EFFECT_OBJECT_HOME:
    case MOTECH_GAME_EFFECT_OBJECT_GIVE:
    case MOTECH_GAME_EFFECT_OBJECT_DROP:
        break;
    default:
        G_Fatal("game mode %s: the game has no effect %u", g_mode_host.match.mode->id, effect->kind);
    }
}

/**
 * Moves the arrow of a mode that carries one.
 * @param world The players.
 */
static void follow_arrow(const CPlayerPool *world) {
    if ((g_mode_host.match.mode->traits & MOTECH_GAME_TRAIT_CARRY) == 0) {
        return;
    }
    const MoTechGameObject *arrow = &g_mode_host.match.objects[MODE_ARROW_OBJECT];
    ModeArrow_Follow(arrow, world, arrow->carrier == MOTECH_GAME_SEAT_NONE ? nullptr : player_of(world, arrow->carrier));
}

/** Writes one line to the log about the round or match that just ended: who won it, -1 for nobody, and the falls so far. */
static void log_end(void) {
    const MoTechGameMatch *match = &g_mode_host.match;
    const bool over = match->phase == MOTECH_GAME_PHASE_MATCH_OVER;
    const MoTechGameResult won = over ? match->result : match->round_result;
    uint32_t falls = 0;
    for (uint32_t i = 0; i < match->seat_count; i++) {
        falls += match->seats[i].falls;
    }
    (void)fprintf(stderr, "game mode %s: %s %u ended after %u ticks, seat %d team %d won by rule %u, %u falls\n",
                  match->mode->id, over ? "match in round" : "round", match->round, match->round_ticks, (int)won.seat,
                  (int)won.team, won.rule, falls);
}

/**
 * Runs the match of a mode for one frame.
 * @param world The players of the match.
 * @return True when a mode decides the match.
 */
bool G_GameModeFrame(CPlayerPool *world) {
    if (g_mode_host.match.mode == nullptr) {
        return false;
    }
    if (!ModeHost_Runs(&g_mode_host) || g_gameSettings.counters.elapsed != 0 || g_gameSettings.local == 0) {
        return true;
    }
    if (Runner_TakeRoundEnd(RUNNER_END_TIME_UP) || Runner_TakeRoundEnd(RUNNER_END_WIN)) {
        Playerai_EndRound(world);
        return true;
    }
    /* The match waits for a message on the screen, for the pause and for the flight over the arena. */
    if (Menu_CountLiveNodes((void *)&g_gameSession.match.messages.list.head) != 0 || g_gameSession.simFrozen != 0 ||
        Playerai_CountActivePlayers((char *)world) == 0) {
        return true;
    }
    ModeHostSeat seats[MODE_HOST_SEATS];
    see_seats(world, seats);
    const bool played = g_mode_host.match.phase == MOTECH_GAME_PHASE_PLAY;
    const int code = ModeHost_Frame(&g_mode_host, seats, g_frameElapsedTime);
    if (code != MOTECH_OK) {
        G_Fatal("game mode %s: the match stopped, status %d", g_mode_host.match.mode->id, code);
    }
    show_match();
    if (played && g_mode_host.match.phase != MOTECH_GAME_PHASE_PLAY) {
        log_end();
    }
    if (!ModeHost_Runs(&g_mode_host)) {
        Playerai_EndRound(world);
        return true;
    }
    for (uint32_t i = 0; i < g_mode_host.effect_count; i++) {
        carry_out(world, &g_mode_host.effects[i]);
    }
    follow_arrow(world);
    return true;
}
