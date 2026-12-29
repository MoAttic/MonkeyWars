/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which cues of a pack character start in a step of the match, from how it moves and fights. Nothing here knows the
 * game, its names or its audio: the caller brings the moves and plays what a step answers.
 */
#ifndef FIGHTER_VOICE_H
#define FIGHTER_VOICE_H

#include <stdint.h>

#include "audio/s_cues.h"

/** The cues that a step can start, one bit each. */
enum : uint32_t {
    FIGHTER_CUE_FOOTSTEP = 1,
    FIGHTER_CUE_JUMP = 2,
    FIGHTER_CUE_LAND = 4,
    FIGHTER_CUE_ATTACK = 8,
    FIGHTER_CUE_QUIP = 16,
    FIGHTER_CUE_ENEMY_SPOT = 32
};

/** The most foes that a fighter can tell apart, one bit of FighterMoves.seen each. */
enum { FIGHTER_FOES = 16 };

/** Seconds without a shot after which the next one starts a new attack. */
static constexpr float FIGHTER_ATTACK_GAP = 0.75f;
/** Seconds without a target in sight after which the next one starts a new fight. */
static constexpr float FIGHTER_FIGHT_GAP = 2.0f;
/** Seconds out of view after which a foe that comes back is spotted anew. */
static constexpr float FIGHTER_SIGHT_GAP = 2.0f;

/** What one fighter did so far. All zero for one that was just placed. */
typedef struct FighterVoice {
    bool airborne;
    float stride;   /* the share of the next stride that is done */
    float attack;   /* seconds the attack goes on without another shot */
    float fight;    /* seconds the fight goes on without a target in sight */
    float cooldown; /* seconds until the next quip or enemy_spot may come */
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
    bool targeting; /* a bot with its target in sight, about to attack. Never set for a human */
    uint32_t seen;  /* the foes in view, one bit each */
    float draw;     /* a random number from 0 up to 1 */
} FighterMoves;

/**
 * Steps the voice of a fighter.
 * @param voice The voice.
 * @param moves The step.
 * @param quip The chance and the cooldown of what it says, which quip and enemy_spot share. nullptr for a silent fighter.
 * @return The cues that start, as bits.
 */
uint32_t FighterVoice_Step(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip);

#endif
