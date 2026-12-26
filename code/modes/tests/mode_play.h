/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match without a game: seats that stand or not, who caused their falls and frames of time. Every seat that the host lets
 * enter stands in the next frame, as the game does it. */
#ifndef MODE_PLAY_H
#define MODE_PLAY_H

#include <string.h>

#include "modes/mode_host.h"
#include "modes/modes.h"
#include "test_check.h"

typedef struct ModePlay {
    ModeHost host;
    ModeHostSeat seats[MODE_HOST_SEATS];
} ModePlay;

/** Puts a seat into the world. */
static inline void Play_Stand(ModePlay *play, uint32_t seat) {
    play->seats[seat] = (ModeHostSeat){
        .seated = true, .standing = true, .reaches = MODE_HOST_NOTHING, .credited = MOTECH_GAME_SEAT_NONE};
}

/** Runs one frame, then places who may enter. */
static inline void Play_Frame(ModePlay *play, float elapsed) {
    Test_Check(ModeHost_Frame(&play->host, play->seats, elapsed) == MOTECH_OK, "a frame runs");
    for (uint32_t i = 0; i < play->host.effect_count; i++) {
        if (play->host.effects[i].kind == MOTECH_GAME_EFFECT_RESPAWN) {
            Play_Stand(play, play->host.effects[i].seat);
        }
    }
}

/** Starts a mode with the first `count` seats, in teams dealt in turn when `teams` is not 0, and stands them up. */
static inline void Play_Start(ModePlay *play, const MoTechGameModeDef *mode, const int32_t *values, uint32_t count,
                              uint32_t teams) {
    ModeHostSetup setup = {.mode = mode,
                           .values = values,
                           .markers = MOTECH_GAME_MARKER_SPAWN_FFA,
                           .teams = teams,
                           .seed = 7};
    memset(play, 0, sizeof *play);
    for (uint32_t i = 0; i < MODE_HOST_SEATS; i++) {
        setup.seated[i] = i < count;
        setup.team[i] = i < count && teams > 0 ? i % teams : MOTECH_GAME_TEAM_NONE;
        play->seats[i] = (ModeHostSeat){.seated = i < count,
                                        .standing = i < count,
                                        .reaches = MODE_HOST_NOTHING,
                                        .credited = MOTECH_GAME_SEAT_NONE};
    }
    Test_Check(ModeHost_Start(&play->host, &setup) == MOTECH_OK, "the match starts");
    Play_Frame(play, 0.5f);
}

/** A seat falls by another, by itself or by nobody. */
static inline void Play_Fall(ModePlay *play, uint32_t victim, uint32_t credited) {
    play->seats[victim].standing = false;
    play->seats[victim].credited = credited;
    Play_Frame(play, 0.5f);
}

/** The game brings a fallen seat back, when the mode lets it. */
static inline void Play_Return(ModePlay *play, uint32_t seat) {
    Test_Check(ModeHost_MayEnter(&play->host, seat), "the seat may return");
    Play_Stand(play, seat);
    Play_Frame(play, 0.5f);
}

/** Lets a number of ticks pass, two frames for each. */
static inline void Play_Ticks(ModePlay *play, int32_t ticks) {
    for (int32_t i = 0; i < ticks * 2; i++) {
        Play_Frame(play, 0.5f);
    }
}

/** What a seat is shown. */
static inline ModeHostDisplay Play_Show(const ModePlay *play, uint32_t seat) {
    ModeHostDisplay show;
    Test_Check(ModeHost_Display(&play->host, seat, &show) == MOTECH_OK, "a seat has a display");
    return show;
}

#endif
