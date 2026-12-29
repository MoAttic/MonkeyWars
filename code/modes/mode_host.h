/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The match of one mode as the game plays it. Each frame the game says who sits, who stands and who caused each fall.
 * The host states that as facts, runs the ticks and answers who enters the world now. It knows no record of the game. A match
 * type of the cartridge states each fact at once and keeps its own clock instead.
 */
#ifndef MODES_MODE_HOST_H
#define MODES_MODE_HOST_H

#include <stdint.h>

#include "motech/gamemode.h"
#include "motech/shared_random.h"
#include "qcommon/com_seat.h"

enum {
    MODE_HOST_SEATS = COM_SEAT_MAX, /* the player settings records of the game */
    MODE_HOST_TICKS = 15,  /* ticks of a second, the unit of the frame time */
    MODE_HOST_PAUSE = 45,  /* ticks between two rounds */
    MODE_HOST_EFFECTS = 64 /* more than the modes ask for in one frame */
};

/** The object of a seat that is at none. */
#define MODE_HOST_NOTHING UINT32_MAX

/** What the game sees of one seat in a frame. */
typedef struct ModeHostSeat {
    bool seated;       /* takes part in the match */
    bool standing;     /* is in the world and alive */
    uint32_t reaches;  /* the object the seat is at, or MODE_HOST_NOTHING */
    uint32_t credited; /* who caused the fall of a seat that does not stand, itself for a suicide, or MOTECH_GAME_SEAT_NONE */
} ModeHostSeat;

/** What a match starts from. */
typedef struct ModeHostSetup {
    const MoTechGameModeDef *mode;
    const int32_t *values; /* one for each rule of the mode */
    uint32_t markers;      /* MoTechGameMarkers of the arena */
    uint32_t teams;        /* 0 for off, and a mode may then give every seat a team of its own */
    bool seated[MODE_HOST_SEATS];
    uint32_t team[MODE_HOST_SEATS]; /* MOTECH_GAME_TEAM_NONE without one */
    uint64_t seed;
} ModeHostSetup;

/** One match. A zeroed host has none. */
typedef struct ModeHost {
    MoTechGameMatch match;
    MoTechGameSeat seats[MODE_HOST_SEATS];
    MoTechGameTeam teams[MODE_HOST_SEATS];
    MoTechSharedRandom random;
    MoTechGameEffect effects[MODE_HOST_EFFECTS]; /* what the game carries out after this frame, in order */
    uint32_t effect_count;
    float clock; /* the part of a tick that ran */
    float pause; /* ticks since the round ended */
} ModeHost;

/** What the display of a seat shows. */
typedef struct ModeHostDisplay {
    int32_t score;
    float time; /* ticks left, or -1 without a limit */
} ModeHostDisplay;

/**
 * Starts a match and its effects. The match points into the host, so the host stays in its place until the match is over.
 * @return MOTECH_OK, or the refusal of MoTech, which leaves no running match.
 */
int ModeHost_Start(ModeHost *host, const ModeHostSetup *setup);

/** Tells whether a match runs, its rounds and the time between them included. */
bool ModeHost_Runs(const ModeHost *host);

/** Tells whether the game may place a seat in the world. A standing seat, one that is out and all between rounds may not. */
bool ModeHost_MayEnter(const ModeHost *host, uint32_t seat);

/**
 * Runs one frame. The game then carries out the effects. A new round asks for a respawn of every seat.
 * @param host The host, with a match that runs.
 * @param seats What the game sees of each seat.
 * @param elapsed The time of the frame in ticks.
 * @return MOTECH_OK, or a refusal that ended the match without a winner.
 */
int ModeHost_Frame(ModeHost *host, const ModeHostSeat seats[MODE_HOST_SEATS], float elapsed);

/**
 * States a fall at once. A seat that the match had not seen before enters it first.
 * @param host The host, with a match in play.
 * @param victim The seat that fell.
 * @param credited The seat that caused it, itself for a suicide.
 * @return MOTECH_OK, or the refusal of MoTech.
 */
int ModeHost_Fall(ModeHost *host, uint32_t victim, uint32_t credited);

/**
 * States at once that a seat reached an object. A seat that the match had not seen before enters it first.
 * @param host The host, with a match in play.
 * @param seat The seat.
 * @param object The object.
 * @return MOTECH_OK, or the refusal of MoTech.
 */
int ModeHost_Touch(ModeHost *host, uint32_t seat, uint32_t object);

/**
 * Runs one tick, whatever the time.
 * @param host The host, with a match in play.
 * @return MOTECH_OK, or the refusal of MoTech.
 */
int ModeHost_Tick(ModeHost *host);

/**
 * Runs the ticks that a clock of the game is ahead. A match without a time limit has none.
 * @param host The host.
 * @param left The time the clock shows, in ticks. A part of a tick counts as a whole one.
 * @return MOTECH_OK, or the refusal of MoTech.
 */
int ModeHost_FollowClock(ModeHost *host, float left);

/**
 * Reads what a seat is shown.
 * @return MOTECH_OK, or the refusal of the mode.
 */
int ModeHost_Display(const ModeHost *host, uint32_t seat, ModeHostDisplay *out);

#endif
