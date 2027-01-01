/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The start of a match type of the cartridge, and the roles of the two that have one. See PORT/MATCH_ROLES.H.
 * mode_score.c counts the falls and ends the match. The unit calls nothing of the game, so every part of the game may ask.
 */
#include <stdio.h>
#include <stdlib.h>

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"
#include "modes/mode_cartridge.h"
#include "modes/mode_state.h"
#include "modes/modes.h"

/** The items that only a role can use, by object id. */
enum { ITEM_RETALIATION = 3030, ITEM_FLAG = 3031 };

ModeHost g_cartridge_host;

/**
 * Tells whether the match takes facts. One that is over keeps its roles until the menus take over.
 * @return True while it is in play.
 */
static bool in_play(void) {
    return g_cartridge_host.match.phase == MOTECH_GAME_PHASE_PLAY;
}

/**
 * Stops the game on a refusal of MoTech, which is a defect of this build.
 * @param status What MoTech returned.
 * @param fact What the game stated.
 */
void Cartridge_Require(int status, const char *fact) {
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "match roles: %s refused, status %d\n", fact, status);
        abort();
    }
}

/**
 * Finds the seat of a settings record.
 * @param record The record.
 * @return The seat, or MOTECH_GAME_SEAT_NONE for the record of a player outside a match.
 */
uint32_t Cartridge_SeatOf(const Shared_PlayerSettingsRecord *record) {
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        if (record == &g_gameSettings.playerSettings[i]) {
            return i;
        }
    }
    return MOTECH_GAME_SEAT_NONE;
}

/**
 * Tells whether a player holds one of some flags.
 * @param record The record of the player.
 * @param flags The flags.
 * @return True when it does.
 */
static bool holds(const Shared_PlayerSettingsRecord *record, uint32_t flags) {
    const uint32_t seat = g_cartridge_host.match.mode != nullptr ? Cartridge_SeatOf(record) : MOTECH_GAME_SEAT_NONE;
    return seat != MOTECH_GAME_SEAT_NONE && (g_cartridge_host.seats[seat].flags & flags) != 0;
}

/**
 * Gives the seat of a player that takes a role. A player that joined after the start takes part from here on.
 * @param record The record of the player.
 * @return The seat.
 */
static uint32_t seat_for_role(const Shared_PlayerSettingsRecord *record) {
    const uint32_t seat = Cartridge_SeatOf(record);
    Cartridge_Require(seat != MOTECH_GAME_SEAT_NONE ? MOTECH_OK : MOTECH_ERR_INVALID, "a role without a seat");
    g_cartridge_host.seats[seat].flags |= MOTECH_GAME_SEAT_PRESENT;
    return seat;
}

/**
 * Turns a time limit of the game into the value of a rule.
 * @param ticks The limit in ticks. The game has 0 or less for none.
 * @return The seconds.
 */
static int32_t seconds_of(float ticks) {
    const float seconds = ticks / (float)MODE_HOST_TICKS;
    if (!(seconds > 0.0f)) {
        return 0;
    }
    return seconds < (float)CARTRIDGE_SECONDS_MAX ? (int32_t)seconds : CARTRIDGE_SECONDS_MAX;
}

/**
 * Reads the limit that a mode is played to.
 * @param kind The match type.
 * @return The value of the first rule, 0 for none.
 */
static int32_t goal_of(int kind) {
    const CGameStatus *status = &g_gameSettings.counters;
    int32_t goal = status->mode;
    if (Modes_GoalOf(kind) == MODES_GOAL_TAGS) {
        goal = status->m_FragTagLimit;
    } else if (Modes_GoalOf(kind) == MODES_GOAL_FLAGS) {
        goal = status->otherLimit;
    }
    return goal > 0 ? goal : 0;
}

/**
 * Starts the match.
 * @param kind The match type.
 */
void G_RolesStart(int kind) {
    const MoTechGameModeDef *mode = Modes_Cartridge(kind);
    G_RolesEnd();
    Cartridge_ForgetEnd();
    if (mode == nullptr) {
        return;
    }
    const int32_t values[] = {goal_of(kind), seconds_of(g_gameSettings.counters.timeLimit)};
    ModeHostSetup setup = {.mode = mode, .values = values, .markers = mode->markers};
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        setup.seated[i] = g_gameSettings.playerSettings[i].enabled != 0;
        setup.team[i] = MOTECH_GAME_TEAM_NONE; /* people have none yet, so Cartridge_ReadTeams reads them all later */
    }
    Cartridge_Require(ModeHost_Start(&g_cartridge_host, &setup), mode->id);
}

/** Ends the match. */
void G_RolesEnd(void) {
    g_cartridge_host = (ModeHost){0};
}

/**
 * Tells whether the match is Frag Tag.
 * @return True when it is.
 */
bool G_FragTagRuns(void) {
    return g_cartridge_host.match.mode == &g_mode_frag_tag;
}

/**
 * Tells whether the match is Capture the Flag.
 * @return True when it is.
 */
bool G_CaptureRuns(void) {
    return g_cartridge_host.match.mode == &g_mode_capture_the_flag;
}

/**
 * Tells whether a player is a monkey.
 * @param record The record of the player.
 * @return True for a marked seat.
 */
bool G_IsMonkey(const Shared_PlayerSettingsRecord *record) {
    return holds(record, MOTECH_GAME_SEAT_MARKED);
}

/**
 * Tells whether a player carries the flag.
 * @param record The record of the player.
 * @return True for the carrier.
 */
bool G_HasFlag(const Shared_PlayerSettingsRecord *record) {
    return holds(record, MOTECH_GAME_SEAT_CARRIES);
}

/**
 * Tells whether the others hunt a player.
 * @param record The record of the player.
 * @return True for a monkey and for the carrier.
 */
bool G_IsHunted(const Shared_PlayerSettingsRecord *record) {
    return holds(record, MOTECH_GAME_SEAT_MARKED | MOTECH_GAME_SEAT_CARRIES);
}

/**
 * Tells whether any player carries the flag.
 * @return True when one does.
 */
bool G_FlagIsCarried(void) {
    return G_CaptureRuns() && g_cartridge_host.match.objects[CAPTURE_FLAG].state == MOTECH_GAME_OBJECT_CARRIED;
}

/**
 * Tells whether the flag waits for a player.
 * @return True in Capture the Flag while no player carries it.
 */
bool G_FlagIsFree(void) {
    return G_CaptureRuns() && !G_FlagIsCarried();
}

/**
 * Tells whether a spawner of the arena may offer an item.
 * @param item The object id of the item.
 * @return False for the Retaliation outside Frag Tag, and for the flag unless it waits for a player.
 */
bool G_RolesOfferItem(int32_t item) {
    switch (item) {
    case ITEM_RETALIATION:
        return G_FragTagRuns();
    case ITEM_FLAG:
        return G_FlagIsFree();
    default:
        return true;
    }
}

/**
 * Makes a player a monkey.
 * @param record The record of the player.
 */
void G_MonkeyMark(const Shared_PlayerSettingsRecord *record) {
    Cartridge_Require(G_FragTagRuns() ? MOTECH_OK : MOTECH_ERR_INVALID, "a monkey outside Frag Tag");
    g_cartridge_host.seats[seat_for_role(record)].flags |= MOTECH_GAME_SEAT_MARKED;
}

/**
 * Makes a monkey a fighter again.
 * @param record The record of the player.
 */
void G_MonkeyFree(const Shared_PlayerSettingsRecord *record) {
    if (G_IsMonkey(record)) {
        g_cartridge_host.seats[Cartridge_SeatOf(record)].flags &= ~(uint32_t)MOTECH_GAME_SEAT_MARKED;
    }
}

/**
 * Gives a free flag to a player.
 * @param record The record of the player.
 * @return True when the player carries it now and did not before.
 */
bool G_FlagClaim(const Shared_PlayerSettingsRecord *record) {
    if (!G_FlagIsFree() || !in_play()) {
        return false;
    }
    Cartridge_Require(ModeHost_Touch(&g_cartridge_host, seat_for_role(record), CAPTURE_FLAG), "a claim of the flag");
    return true;
}

/**
 * Takes the flag from its carrier at a base, for a capture.
 * @param record The record of the player.
 */
void G_FlagCapture(const Shared_PlayerSettingsRecord *record) {
    if (G_HasFlag(record) && in_play()) {
        const uint32_t seat = Cartridge_SeatOf(record);
        Cartridge_ReadTeams();
        Cartridge_Require(ModeHost_Touch(&g_cartridge_host, seat, CAPTURE_BASE), "a capture");
        Cartridge_ShowScore(seat);
    }
}

/**
 * Takes every role from a player.
 * @param record The record of the player.
 */
void G_RolesClear(const Shared_PlayerSettingsRecord *record) {
    G_MonkeyFree(record);
    if (G_HasFlag(record) && in_play()) {
        Cartridge_Require(ModeHost_Touch(&g_cartridge_host, Cartridge_SeatOf(record), CAPTURE_GROUND), "the loss of the flag");
    }
}
