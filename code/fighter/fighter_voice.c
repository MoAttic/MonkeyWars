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
 * Steps the fight of a bot. Each new fight draws once, so a long one does not repeat the line.
 * @param voice The voice.
 * @param moves The step.
 * @param quip The chance and the cooldown.
 * @return The quip when the draw falls to it.
 */
static uint32_t provoke(FighterVoice *voice, const FighterMoves *moves, const S_PackQuip *quip) {
    const bool begins = moves->targeting && voice->fight <= 0.0f;
    voice->fight = moves->targeting ? FIGHTER_FIGHT_GAP : run_down(voice->fight, moves->seconds);
    if (!begins || !quip)
        return 0;
    if (voice->cooldown > 0.0f || moves->draw >= quip->chance)
        return 0;
    voice->cooldown = quip->cooldown;
    return FIGHTER_CUE_QUIP;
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
    return cues | provoke(voice, moves, quip);
}
