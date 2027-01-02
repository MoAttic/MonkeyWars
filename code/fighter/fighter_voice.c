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
 * Steps the sight. Each foe that comes into view draws once, so one that stays there does not repeat a line. The first one
 * after a time without any begins a fight.
 * @param voice The voice.
 * @param moves The step.
 * @param lines The lines of the fighter.
 * @return The line at the sight of a foe, or 0. A draw that falls to both the quip and the spot gives each of them one half,
 * and one that falls to neither may fall to the cry.
 */
static uint32_t spot(FighterVoice *voice, const FighterMoves *moves, const FighterLines *lines) {
    bool fresh = false, begins = true;
    for (uint32_t foe = 0; foe < FIGHTER_FOES; ++foe) {
        const bool seen = Com_SeatIn(moves->seen, (int)foe), known = voice->known[foe] > 0.0f;
        const bool arrives = seen && !known;
        fresh = fresh || arrives;
        begins = begins && !known;
        voice->known[foe] = seen ? FIGHTER_SIGHT_GAP : run_down(voice->known[foe], moves->seconds);
    }
    if (!fresh || voice->cooldown > 0.0f)
        return 0;
    const bool quips = begins && moves->draw < lines->quip.chance;
    const bool spots = moves->draw < (quips ? lines->spot.chance / 2 : lines->spot.chance);
    if (!quips && !spots) {
        if (moves->draw >= lines->cry.chance)
            return 0;
        voice->cooldown = lines->cry.cooldown;
        return FIGHTER_CUE_CRY;
    }
    voice->cooldown = spots ? lines->spot.cooldown : lines->quip.cooldown;
    return spots ? FIGHTER_CUE_ENEMY_SPOT : FIGHTER_CUE_QUIP;
}

uint32_t FighterVoice_Step(FighterVoice *voice, const FighterMoves *moves, const FighterLines *lines) {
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
    return cues | spot(voice, moves, lines);
}
