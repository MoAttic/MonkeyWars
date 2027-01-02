/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which cues of a pack character start in a step of the match, from how it moves and fights. Nothing here knows the
 * game, its names or its audio: the caller brings the moves and plays what a step answers.
 */
#ifndef FIGHTER_VOICE_H
#define FIGHTER_VOICE_H

#include <stdint.h>

#include "audio/s_cues.h"
#include "qcommon/com_seat.h"

/** The cues that a step can start, one bit each. */
enum : uint32_t {
    FIGHTER_CUE_FOOTSTEP = 1,
    FIGHTER_CUE_JUMP = 2,
    FIGHTER_CUE_LAND = 4,
    FIGHTER_CUE_ATTACK = 8,
    FIGHTER_CUE_QUIP = 16,
    FIGHTER_CUE_ENEMY_SPOT = 32,
    FIGHTER_CUE_CRY = 64 /* the battle cry at the sight of a foe */
};

/** The most foes that a fighter can tell apart, every seat of a match. */
enum { FIGHTER_FOES = COM_SEAT_MAX };

/** Seconds without a shot after which the next one starts a new attack. */
static constexpr float FIGHTER_ATTACK_GAP = 0.75f;
/** Seconds out of view after which a foe that comes back is spotted anew. A fight ends once this is so for every foe. */
static constexpr float FIGHTER_SIGHT_GAP = 2.0f;

/** What one fighter did so far. All zero for one that was just placed. */
typedef struct FighterVoice {
    bool airborne;
    float stride;   /* the share of the next stride that is done */
    float attack;   /* seconds the attack goes on without another shot */
    float cooldown; /* seconds until the next line at the sight of a foe may come */
    float known[FIGHTER_FOES]; /* seconds that each foe stays spotted without being in view */
} FighterVoice;

/** What a fighter does in one step. */
typedef struct FighterMoves {
    float seconds;
    bool alive;
    bool airborne;  /* in a jump or a leap */
    bool swimming;  /* a jump that ends here ends in a splash */
    float stride;   /* the share of a stride that the step covers, 0 for a fighter that does not walk */
    bool shooting;
    Com_SeatMask seen; /* the foes in view */
    float draw;     /* a random number from 0 up to 1 */
} FighterMoves;

/** How often a fighter says each of its lines. A chance of 0 is a line that it does not have. */
typedef struct FighterLines {
    S_PackQuip quip; /* at the first foe of a fight */
    S_PackQuip spot; /* at each foe */
    S_PackQuip cry;  /* at each foe, when the draw falls to neither of the other two */
} FighterLines;

/** How often a melee attacker calls its battle cry at the sight of a foe. */
static constexpr S_PackQuip FIGHTER_CRY = {.chance = 0.4f, .cooldown = 4.0f};

/**
 * Steps the voice of a fighter.
 * @param voice The voice.
 * @param moves The step.
 * @param lines What it says at the sight of a foe. One cooldown holds every line back.
 * @return The cues that start, as bits.
 */
uint32_t FighterVoice_Step(FighterVoice *voice, const FighterMoves *moves, const FighterLines *lines);

#endif
