/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "fighter/fighter_voice.h"

/**
 * Counts a time down to 0.
 * @param left Seconds left.
 * @param seconds The step.
 * @return Seconds left after it.
 */
static float run_down(float left, float seconds) {
    return left > seconds ? left - seconds : 0.0f;
}

/**
 * Steps the walk.
 * @param voice The voice.
 * @param stride The share of a stride in this step, 0 for a fighter that stands.
 * @return The footstep, once for each full stride.
 */
static uint32_t walk(FighterVoice *voice, float stride) {
    voice->stride = stride > 0.0f ? voice->stride + stride : 0.0f;
    if (voice->stride < 1.0f)
        return 0;
    voice->stride -= 1.0f;
    return FIGHTER_CUE_FOOTSTEP;
}

/**
 * Says a line when the cooldown is over and the draw falls to it.
 * @param voice The voice.
 * @param moves The step.
 * @param quip The chance and the cooldown, nullptr for a silent fighter.
 * @param cue The cue of the line.
 * @return The cue, or 0.
 */
static uint32_t speak(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip, uint32_t cue) {
    if (!quip || voice->cooldown > 0.0f || moves->draw >= quip->chance)
        return 0;
    voice->cooldown = quip->cooldown;
    return cue;
}

/**
 * Steps the sight. Each foe that comes into view draws once, so one that stays there does not repeat the line.
 * @param voice The voice.
 * @param moves The step.
 * @param quip The chance and the cooldown.
 * @return The line at the sight of an enemy.
 */
static uint32_t spot(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip) {
    bool fresh = false;
    for (uint32_t foe = 0; foe < FIGHTER_FOES; ++foe) {
        const bool seen = moves->seen >> foe & 1u;
        if (seen && voice->known[foe] <= 0.0f)
            fresh = true;
        voice->known[foe] = seen ? FIGHTER_SIGHT_GAP : run_down(voice->known[foe], moves->seconds);
    }
    return fresh ? speak(voice, moves, quip, FIGHTER_CUE_ENEMY_SPOT) : 0;
}

/**
 * Steps the fight of a bot. Each new fight draws once, so a long one does not repeat the line.
 * @param voice The voice.
 * @param moves The step.
 * @param quip The chance and the cooldown.
 * @return The quip when the draw falls to it.
 */
static uint32_t provoke(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip) {
    const bool begins = moves->targeting && voice->fight <= 0.0f;
    voice->fight = moves->targeting ? FIGHTER_FIGHT_GAP : run_down(voice->fight, moves->seconds);
    return begins ? speak(voice, moves, quip, FIGHTER_CUE_QUIP) : 0;
}

uint32_t FighterVoice_Step(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip) {
    voice->cooldown = run_down(voice->cooldown, moves->seconds);
    if (!moves->alive) {
        *voice = (FighterVoice){.cooldown = voice->cooldown};
        return 0;
    }
    uint32_t cues = walk(voice, moves->airborne ? 0.0f : moves->stride);
    if (moves->airborne && !voice->airborne)
        cues |= FIGHTER_CUE_JUMP;
    if (!moves->airborne && voice->airborne && !moves->swimming)
        cues |= FIGHTER_CUE_LAND;
    voice->airborne = moves->airborne;
    if (moves->shooting && voice->attack <= 0.0f)
        cues |= FIGHTER_CUE_ATTACK;
    voice->attack = moves->shooting ? FIGHTER_ATTACK_GAP : run_down(voice->attack, moves->seconds);
    cues |= spot(voice, moves, quip);
    return cues | provoke(voice, moves, quip);
}
