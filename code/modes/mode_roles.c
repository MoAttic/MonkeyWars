/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The roles of the two match types of the cartridge that have one. See PORT/MATCH_ROLES.H. The game plays the rules of
 * both, so this match gets no tick and only the facts that move a role. The unit calls nothing of the game, so every part of
 * the game may ask.
 */
#include <stdio.h>
#include <stdlib.h>

#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/MATCH_ROLES.H"
#include "modes/modes.h"
#include "motech/shared_random.h"

enum {
    ROLE_SEATS = sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0],
    ROLE_TICKS = 15,  /* ticks of a second, the unit of the frame time */
    ROLE_EFFECTS = 2 /* the flag and the bases at the start of a round */
};

/** The match. It has no mode while no role exists. */
static MoTechGameMatch s_match;
static MoTechGameSeat s_seats[ROLE_SEATS];
static MoTechSharedRandom s_random; /* no role is drawn here */
static MoTechGameEffect s_effects[ROLE_EFFECTS];

/**
 * Makes the step for one call into MoTech. The match keeps the state of the flag, so the game has no effect to carry out.
 * @return The step.
 */
static MoTechGameStep step_of(void) {
    return (MoTechGameStep){
        .match = &s_match, .random = &s_random, .effects = s_effects, .effect_capacity = ROLE_EFFECTS};
}

/**
 * Stops the game on a refusal of MoTech, which is a defect of this build.
 * @param status What MoTech returned.
 * @param fact What the game stated.
 */
static void require(int status, const char *fact) {
    if (status != MOTECH_OK) {
        (void)fprintf(stderr, "match roles: %s refused, status %d\n", fact, status);
        abort();
    }
}

/**
 * Gives the seat of a settings record.
 * @param record The record.
 * @return The seat, or MOTECH_GAME_SEAT_NONE for the record of a player outside a match.
 */
static uint32_t seat_of(const Shared_PlayerSettingsRecord *record) {
    for (uint32_t i = 0; i < ROLE_SEATS; i++) {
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
    const uint32_t seat = s_match.mode != nullptr ? seat_of(record) : MOTECH_GAME_SEAT_NONE;
    return seat != MOTECH_GAME_SEAT_NONE && (s_seats[seat].flags & flags) != 0;
}

/**
 * Gives the seat of a player that takes a role. A player that joined after the start takes part from here on.
 * @param record The record of the player.
 * @return The seat.
 */
static uint32_t seat_for_role(const Shared_PlayerSettingsRecord *record) {
    const uint32_t seat = seat_of(record);
    require(seat != MOTECH_GAME_SEAT_NONE ? MOTECH_OK : MOTECH_ERR_INVALID, "a role without a seat");
    s_seats[seat].flags |= MOTECH_GAME_SEAT_PRESENT;
    return seat;
}

/**
 * Starts the roles.
 * @param kind The match type.
 */
void G_RolesStart(int kind) {
    G_RolesEnd();
    if (kind != MODES_KIND_CAPTURE_THE_FLAG && kind != MODES_KIND_FRAG_TAG) {
        return;
    }
    const MoTechGameModeDef *mode = kind == MODES_KIND_FRAG_TAG ? &g_mode_frag_tag : &g_mode_capture_the_flag;
    for (uint32_t i = 0; i < ROLE_SEATS; i++) {
        s_seats[i].flags = g_gameSettings.playerSettings[i].enabled != 0 ? MOTECH_GAME_SEAT_PRESENT : 0;
        s_seats[i].team = MOTECH_GAME_TEAM_NONE; /* the records of the game hold the teams */
    }
    const MoTechGameSetup setup = {.mode = mode,
                                   .seats = s_seats,
                                   .seat_count = ROLE_SEATS,
                                   .ticks_per_second = ROLE_TICKS,
                                   .markers = mode->markers};
    MoTechGameStep step = step_of();
    require(motech_game_match_start(&step, &setup), mode->id);
}

/** Ends the roles. */
void G_RolesEnd(void) {
    s_match = (MoTechGameMatch){0};
    for (uint32_t i = 0; i < ROLE_SEATS; i++) {
        s_seats[i] = (MoTechGameSeat){0};
    }
}

/**
 * Tells whether the match is Frag Tag.
 * @return True when it is.
 */
bool G_FragTagRuns(void) {
    return s_match.mode == &g_mode_frag_tag;
}

/**
 * Tells whether the match is Capture the Flag.
 * @return True when it is.
 */
bool G_CaptureRuns(void) {
    return s_match.mode == &g_mode_capture_the_flag;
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
    return G_CaptureRuns() && s_match.objects[CAPTURE_FLAG].state == MOTECH_GAME_OBJECT_CARRIED;
}

/**
 * Tells whether the flag waits for a player.
 * @return True in Capture the Flag while no player carries it.
 */
bool G_FlagIsFree(void) {
    return G_CaptureRuns() && !G_FlagIsCarried();
}

/**
 * Makes a player a monkey.
 * @param record The record of the player.
 */
void G_MonkeyMark(const Shared_PlayerSettingsRecord *record) {
    require(G_FragTagRuns() ? MOTECH_OK : MOTECH_ERR_INVALID, "a monkey outside Frag Tag");
    s_seats[seat_for_role(record)].flags |= MOTECH_GAME_SEAT_MARKED;
}

/**
 * Makes a monkey a fighter again.
 * @param record The record of the player.
 */
void G_MonkeyFree(const Shared_PlayerSettingsRecord *record) {
    if (G_IsMonkey(record)) {
        s_seats[seat_of(record)].flags &= ~(uint32_t)MOTECH_GAME_SEAT_MARKED;
    }
}

/**
 * Gives a free flag to a player.
 * @param record The record of the player.
 * @return True when the player carries it now and did not before.
 */
bool G_FlagClaim(const Shared_PlayerSettingsRecord *record) {
    if (!G_FlagIsFree()) {
        return false;
    }
    const uint32_t seat = seat_for_role(record);
    MoTechGameStep step = step_of();
    if ((s_seats[seat].flags & MOTECH_GAME_SEAT_ALIVE) == 0) {
        require(motech_game_match_spawned(&step, seat), "the entry of a carrier");
    }
    require(motech_game_match_touched(&step, seat, CAPTURE_FLAG), "a claim of the flag");
    return true;
}

/**
 * Takes the flag from its carrier at a base.
 * @param record The record of the player.
 */
void G_FlagCapture(const Shared_PlayerSettingsRecord *record) {
    if (G_HasFlag(record)) {
        MoTechGameStep step = step_of();
        require(motech_game_match_touched(&step, seat_of(record), CAPTURE_BASE), "a capture");
    }
}

/**
 * Takes every role from a player.
 * @param record The record of the player.
 */
void G_RolesClear(const Shared_PlayerSettingsRecord *record) {
    G_MonkeyFree(record);
    if (G_HasFlag(record)) {
        MoTechGameStep step = step_of();
        require(motech_game_match_eliminated(&step, seat_of(record), MOTECH_GAME_SEAT_NONE), "the fall of a carrier");
    }
}
