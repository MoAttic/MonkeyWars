/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_voice.c
 * @brief The cues that the moves of a fighter start: strides, jumps, landings, attacks, the quip of a bot and the line at the
 * sight of an enemy.
 */
#include <stdio.h>
#include <stdlib.h>

#include "fighter/fighter_voice.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                  \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static constexpr float STEP = 1.0f / 32.0f;
static constexpr S_PackQuip OFTEN = {.chance = 0.5f, .cooldown = 8.0f};

/**
 * Repeats one step.
 * @param voice The voice.
 * @param moves The step. Its length and its life are filled in.
 * @param quip The quip, nullptr for none.
 * @param seconds How long.
 * @param cue The cue to count.
 * @return How often it started.
 */
static int count(FighterVoice *voice, FighterMoves moves, const S_PackQuip *quip, float seconds, uint32_t cue) {
    int times = 0;
    moves.seconds = STEP;
    moves.alive = true;
    for (int i = (int)(seconds / STEP); i > 0; --i)
        times += (FighterVoice_Step(voice, &moves, quip) & cue) != 0;
    return times;
}

/** A walk steps once for each stride, and a stop or a jump starts the stride over. */
static void check_steps(void) {
    FighterVoice voice = {0};
    const FighterMoves walk = {.stride = 0.125f}, air = {.stride = 0.125f, .airborne = true};
    CHECK(count(&voice, walk, nullptr, 1.0f, FIGHTER_CUE_FOOTSTEP) == 4);
    CHECK(count(&voice, walk, nullptr, 7 * STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, (FighterMoves){0}, nullptr, STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, walk, nullptr, 7 * STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, air, nullptr, 1.0f, FIGHTER_CUE_FOOTSTEP) == 0);
}

/** A jump and its landing sound once. One that ends in the water has no landing. */
static void check_jumps(void) {
    FighterVoice voice = {0};
    const FighterMoves air = {.airborne = true}, ground = {0}, water = {.swimming = true};
    CHECK(count(&voice, ground, nullptr, 1.0f, ~0u) == 0);
    CHECK(count(&voice, air, nullptr, 1.0f, FIGHTER_CUE_JUMP) == 1);
    CHECK(count(&voice, ground, nullptr, 1.0f, FIGHTER_CUE_LAND) == 1);
    CHECK(count(&voice, air, nullptr, 1.0f, FIGHTER_CUE_JUMP) == 1);
    CHECK(count(&voice, water, nullptr, 1.0f, ~0u) == 0);
}

/** A burst is one attack, and a pause makes the next shot another one. */
static void check_attacks(void) {
    FighterVoice voice = {0};
    const FighterMoves fire = {.shooting = true}, rest = {0};
    CHECK(count(&voice, fire, nullptr, 3.0f, FIGHTER_CUE_ATTACK) == 1);
    CHECK(count(&voice, rest, nullptr, FIGHTER_ATTACK_GAP / 2, ~0u) == 0);
    CHECK(count(&voice, fire, nullptr, STEP, FIGHTER_CUE_ATTACK) == 0);
    CHECK(count(&voice, rest, nullptr, FIGHTER_ATTACK_GAP, ~0u) == 0);
    CHECK(count(&voice, fire, nullptr, STEP, FIGHTER_CUE_ATTACK) == 1);
}

/** Each new fight draws once, and the cooldown outlives a death. */
static void check_quips(void) {
    FighterVoice voice = {0};
    const FighterMoves lucky = {.targeting = true, .draw = 0.25f}, unlucky = {.targeting = true, .draw = 0.5f}, alone = {0};
    CHECK(count(&voice, lucky, nullptr, 1.0f, ~0u) == 0); /* a fighter without a quip */
    CHECK(count(&voice, alone, &OFTEN, 60.0f, ~0u) == 0); /* a human never targets */
    CHECK(count(&voice, unlucky, &OFTEN, 5.0f, ~0u) == 0);
    CHECK(count(&voice, lucky, &OFTEN, 5.0f, ~0u) == 0); /* the same fight has had its draw */
    CHECK(count(&voice, alone, &OFTEN, FIGHTER_FIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &OFTEN, 1.0f, FIGHTER_CUE_QUIP) == 1);
    CHECK(count(&voice, alone, &OFTEN, FIGHTER_FIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &OFTEN, 1.0f, ~0u) == 0); /* too soon after the last one */
    const FighterMoves dead = {.seconds = STEP};
    CHECK(FighterVoice_Step(&voice, &dead, &OFTEN) == 0 && voice.fight <= 0.0f && voice.cooldown > 0.0f);
    CHECK(count(&voice, lucky, &OFTEN, 1.0f, ~0u) == 0);
    CHECK(count(&voice, alone, &OFTEN, OFTEN.cooldown, ~0u) == 0);
    CHECK(count(&voice, lucky, &OFTEN, 1.0f, FIGHTER_CUE_QUIP) == 1);
}

/** A foe is spotted once as it comes into view, another one anew, and all of it within one cooldown. */
static void check_sight(void) {
    static constexpr S_PackQuip always = {.chance = 1.0f}, rare = {.chance = 1.0f, .cooldown = 8.0f};
    const FighterMoves none = {0}, one = {.seen = 1u}, both = {.seen = 1u | 1u << (FIGHTER_FOES - 1u)};
    FighterVoice voice = {0};
    CHECK(count(&voice, one, nullptr, 1.0f, ~0u) == 0); /* a fighter without a line */
    voice = (FighterVoice){0};
    CHECK(count(&voice, none, &always, 10.0f, ~0u) == 0);
    CHECK(count(&voice, one, &always, 60.0f, FIGHTER_CUE_ENEMY_SPOT) == 1); /* it stays in view */
    CHECK(count(&voice, none, &always, FIGHTER_SIGHT_GAP / 2, ~0u) == 0);
    CHECK(count(&voice, one, &always, 1.0f, ~0u) == 0); /* it was behind a pillar */
    CHECK(count(&voice, both, &always, 5.0f, FIGHTER_CUE_ENEMY_SPOT) == 1); /* a second foe beside it */
    CHECK(count(&voice, none, &always, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, both, &always, 5.0f, FIGHTER_CUE_ENEMY_SPOT) == 1); /* two at once are one line */

    voice = (FighterVoice){0};
    CHECK(count(&voice, one, &rare, 1.0f, FIGHTER_CUE_ENEMY_SPOT) == 1);
    CHECK(count(&voice, none, &rare, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, one, &rare, rare.cooldown, ~0u) == 0); /* back too soon, and in view as the cooldown ends */
    CHECK(count(&voice, none, &rare, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, one, &rare, 1.0f, FIGHTER_CUE_ENEMY_SPOT) == 1);

    /* a bot that spots its target says one of its two lines */
    const FighterMoves attacks = {.seen = 1u, .targeting = true};
    voice = (FighterVoice){0};
    const FighterMoves first = {.seconds = STEP, .alive = true, .seen = 1u, .targeting = true};
    CHECK(FighterVoice_Step(&voice, &first, &rare) == FIGHTER_CUE_ENEMY_SPOT);
    CHECK(count(&voice, attacks, &rare, 5.0f, ~0u) == 0);
    /* the draw decides, and a life starts without knowing anybody */
    const FighterMoves unlucky = {.seen = 1u, .draw = 0.5f}, dead = {.seconds = STEP, .seen = 1u};
    voice = (FighterVoice){0};
    CHECK(count(&voice, unlucky, &OFTEN, 5.0f, ~0u) == 0);
    CHECK(FighterVoice_Step(&voice, &dead, &always) == 0);
    CHECK(count(&voice, one, &always, 1.0f, FIGHTER_CUE_ENEMY_SPOT) == 1);
}

int main(void) {
    check_steps();
    check_jumps();
    check_attacks();
    check_quips();
    check_sight();
    return 0;
}
