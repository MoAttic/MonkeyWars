/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The takes of the death stage: every death animation of the base characters, first the
 * clip alone and then with the ragdoll it lets go into, and the clock that runs through them. Every
 * time is counted in built frames, so two runs show the same take on the same frame. Nothing here
 * reads the game.
 */
#ifndef DEATH_TAKES_H
#define DEATH_TAKES_H

#include <stdint.h>

#include "motech/death_handoff.h"

typedef struct DeathClip {
    int state;         /* the player state of the death */
    int clip;          /* the animation that state plays */
    const char *cause; /* what kills that way, for the screen */
} DeathClip;

typedef struct DeathTake {
    const DeathClip *clip;
    bool alone;             /* the clip to its end, without a ragdoll */
    bool begins;            /* the fighters stand up again */
    bool kills;             /* they die in this frame */
    bool releases;          /* the clip lets go in this frame. Never in a clip alone */
    double release_seconds; /* the release mark of the clip */
} DeathTake;

/** The death animations, counted from 1. */
enum { DEATH_CLIPS = 10 };

/** A clip that has no release mark, so motech_death_stage gives it the usual one. */
enum { DEATH_CLIP_UNMARKED = 0 };

/**
 * Gives the take that runs in the showing of one clip: first the clip alone, then with its release.
 * @param number The clip, 1 to DEATH_CLIPS.
 * @param frame Built frames since the first take began.
 * @param frames_per_second Built frames in one second, above 0.
 * @param out Receives the take.
 * @return False once both takes are over or for a clip there is not, and out is untouched.
 */
bool DeathTakes_At(int number, uint32_t frame, uint32_t frames_per_second, DeathTake *out);

/**
 * Gives the release marks of the death animations, for motech_death_stage.
 * @return The profile, which lives as long as the program.
 */
const MoTechDeathProfile *DeathTakes_Marks(void);

/**
 * Gives the animation a player state of a death plays.
 * @param state The player state.
 * @return The clip, or DEATH_CLIP_UNMARKED for a state that is no death.
 */
uint32_t DeathTakes_Clip(int state);

#endif
