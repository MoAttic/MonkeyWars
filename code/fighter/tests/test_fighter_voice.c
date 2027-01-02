/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_voice.c
 * @brief The cues that the moves of a fighter start: strides, jumps, landings, attacks and the lines at the sight of an
 * enemy.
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
static constexpr FighterLines SILENT = {0}, QUIPS = {.quip = OFTEN}, SPOTS = {.spot = OFTEN};
static constexpr FighterLines BOTH = {.quip = OFTEN, .spot = OFTEN};

/**
 * Repeats one step.
 * @param voice The voice.
 * @param moves The step. Its length and its life are filled in.
 * @param lines The lines of the fighter.
 * @param seconds How long.
 * @param cue The cue to count.
 * @return How often it started.
 */
static int count(FighterVoice *voice, FighterMoves moves, const FighterLines *lines, float seconds, uint32_t cue) {
    int times = 0;
    moves.seconds = STEP;
    moves.alive = true;
    for (int i = (int)(seconds / STEP); i > 0; --i)
        times += (FighterVoice_Step(voice, &moves, lines) & cue) != 0;
    return times;
}

/** A walk steps once for each stride, and a stop or a jump starts the stride over. */
static void check_steps(void) {
    FighterVoice voice = {0};
    const FighterMoves walk = {.stride = 0.125f}, air = {.stride = 0.125f, .airborne = true};
    CHECK(count(&voice, walk, &SILENT, 1.0f, FIGHTER_CUE_FOOTSTEP) == 4);
    CHECK(count(&voice, walk, &SILENT, 7 * STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, (FighterMoves){0}, &SILENT, STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, walk, &SILENT, 7 * STEP, FIGHTER_CUE_FOOTSTEP) == 0);
    CHECK(count(&voice, air, &SILENT, 1.0f, FIGHTER_CUE_FOOTSTEP) == 0);
}

/** A jump and its landing sound once. One that ends in the water has no landing. */
static void check_jumps(void) {
    FighterVoice voice = {0};
    const FighterMoves air = {.airborne = true}, ground = {0}, water = {.swimming = true};
    CHECK(count(&voice, ground, &SILENT, 1.0f, ~0u) == 0);
    CHECK(count(&voice, air, &SILENT, 1.0f, FIGHTER_CUE_JUMP) == 1);
    CHECK(count(&voice, ground, &SILENT, 1.0f, FIGHTER_CUE_LAND) == 1);
    CHECK(count(&voice, air, &SILENT, 1.0f, FIGHTER_CUE_JUMP) == 1);
    CHECK(count(&voice, water, &SILENT, 1.0f, ~0u) == 0);
}

/** A burst is one attack, and a pause makes the next shot another one. */
static void check_attacks(void) {
    FighterVoice voice = {0};
    const FighterMoves fire = {.shooting = true}, rest = {0};
    CHECK(count(&voice, fire, &SILENT, 3.0f, FIGHTER_CUE_ATTACK) == 1);
    CHECK(count(&voice, rest, &SILENT, FIGHTER_ATTACK_GAP / 2, ~0u) == 0);
    CHECK(count(&voice, fire, &SILENT, STEP, FIGHTER_CUE_ATTACK) == 0);
    CHECK(count(&voice, rest, &SILENT, FIGHTER_ATTACK_GAP, ~0u) == 0);
    CHECK(count(&voice, fire, &SILENT, STEP, FIGHTER_CUE_ATTACK) == 1);
}

/** Each new fight draws once, and the cooldown outlives a death. */
static void check_quips(void) {
    FighterVoice voice = {0};
    const FighterMoves lucky = {.seen = 1u, .draw = 0.25f}, unlucky = {.seen = 1u, .draw = 0.5f}, alone = {0};
    const FighterMoves crowd = {.seen = 3u, .draw = 0.25f};
    CHECK(count(&voice, lucky, &SILENT, 1.0f, ~0u) == 0); /* a fighter without a line */
    CHECK(count(&voice, alone, &QUIPS, 60.0f, ~0u) == 0); /* nobody is in view */
    CHECK(count(&voice, unlucky, &QUIPS, 5.0f, ~0u) == 0);
    CHECK(count(&voice, lucky, &QUIPS, 5.0f, ~0u) == 0); /* the same fight has had its draw */
    CHECK(count(&voice, crowd, &QUIPS, 5.0f, ~0u) == 0); /* a second foe joins it */
    CHECK(count(&voice, alone, &QUIPS, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &QUIPS, 1.0f, FIGHTER_CUE_QUIP) == 1);
    CHECK(count(&voice, alone, &QUIPS, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &QUIPS, 1.0f, ~0u) == 0); /* too soon after the last one */
    const FighterMoves dead = {.seconds = STEP};
    CHECK(FighterVoice_Step(&voice, &dead, &QUIPS) == 0 && voice.known[0] <= 0.0f && voice.cooldown > 0.0f);
    CHECK(count(&voice, lucky, &QUIPS, 1.0f, ~0u) == 0);
    CHECK(count(&voice, alone, &QUIPS, OFTEN.cooldown, ~0u) == 0);
    CHECK(count(&voice, lucky, &QUIPS, 1.0f, FIGHTER_CUE_QUIP) == 1);
}

/**
 * Gives what a fighter with both lines says at the first foe of a fight, and checks that it says no more.
 * @param draw The draw.
 * @return The cue, or 0.
 */
static uint32_t first_line(float draw) {
    FighterVoice voice = {0};
    const FighterMoves first = {.seconds = STEP, .alive = true, .seen = 1u, .draw = draw};
    const uint32_t cue = FighterVoice_Step(&voice, &first, &BOTH);
    CHECK(count(&voice, first, &BOTH, 5.0f, ~0u) == 0);
    return cue;
}

/** One draw decides whether a fighter with both lines speaks and which line it says. */
static void check_both(void) {
    CHECK(first_line(0.0f) == FIGHTER_CUE_ENEMY_SPOT && first_line(0.125f) == FIGHTER_CUE_ENEMY_SPOT);
    CHECK(first_line(0.25f) == FIGHTER_CUE_QUIP && first_line(0.375f) == FIGHTER_CUE_QUIP);
    CHECK(first_line(0.5f) == 0);
}

/** A foe is spotted once as it comes into view, another one anew, and all of it within one cooldown. */
static void check_sight(void) {
    static constexpr FighterLines always = {.spot = {.chance = 1.0f}}, rare = {.spot = {.chance = 1.0f, .cooldown = 8.0f}};
    const FighterMoves none = {0}, one = {.seen = 1u}, both = {.seen = Com_SeatBit(0) | Com_SeatBit(FIGHTER_FOES - 1)};
    FighterVoice voice = {0};
    CHECK(count(&voice, one, &SILENT, 1.0f, ~0u) == 0); /* a fighter without a line */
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
    CHECK(count(&voice, one, &rare, rare.spot.cooldown, ~0u) == 0); /* back too soon, and in view as the cooldown ends */
    CHECK(count(&voice, none, &rare, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, one, &rare, 1.0f, FIGHTER_CUE_ENEMY_SPOT) == 1);

    /* the draw decides, and a life starts without knowing anybody */
    const FighterMoves unlucky = {.seen = 1u, .draw = 0.5f}, dead = {.seconds = STEP, .seen = 1u};
    voice = (FighterVoice){0};
    CHECK(count(&voice, unlucky, &SPOTS, 5.0f, ~0u) == 0);
    CHECK(FighterVoice_Step(&voice, &dead, &always) == 0);
    CHECK(count(&voice, one, &always, 1.0f, FIGHTER_CUE_ENEMY_SPOT) == 1);
}

/** A battle cry has its chance and pause, and the sight of every line. A line of the pack comes before it. */
static void check_cry(void) {
    static constexpr FighterLines cries = {.cry = FIGHTER_CRY};
    static constexpr FighterLines with_spot = {.spot = {.chance = 0.25f, .cooldown = 12.0f}, .cry = FIGHTER_CRY};
    const FighterMoves none = {0}, lucky = {.seen = 1u, .draw = 0.375f}, unlucky = {.seen = 1u, .draw = 0.40625f};
    FighterVoice voice = {0};
    CHECK(FIGHTER_CRY.chance == 0.4f && FIGHTER_CRY.cooldown == 4.0f && FIGHTER_SIGHT_GAP == 2.0f);
    CHECK(count(&voice, unlucky, &cries, 5.0f, ~0u) == 0);
    voice = (FighterVoice){0};
    CHECK(count(&voice, lucky, &cries, 60.0f, FIGHTER_CUE_CRY) == 1); /* it stays in view */
    CHECK(count(&voice, none, &cries, FIGHTER_SIGHT_GAP / 2, ~0u) == 0);
    CHECK(count(&voice, lucky, &cries, 1.0f, ~0u) == 0); /* back within the gap */
    CHECK(count(&voice, none, &cries, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &cries, STEP, FIGHTER_CUE_CRY) == 1);
    CHECK(count(&voice, none, &cries, FIGHTER_SIGHT_GAP, ~0u) == 0);
    CHECK(count(&voice, lucky, &cries, STEP, ~0u) == 0); /* within the pause of 4 seconds */
    CHECK(count(&voice, none, &cries, FIGHTER_CRY.cooldown, ~0u) == 0);
    CHECK(count(&voice, lucky, &cries, STEP, FIGHTER_CUE_CRY) == 1);

    const FighterMoves spotted = {.seen = 1u, .draw = 0.125f};
    voice = (FighterVoice){0};
    CHECK(count(&voice, spotted, &with_spot, STEP, FIGHTER_CUE_ENEMY_SPOT) == 1 && voice.cooldown == 12.0f);
    CHECK(count(&voice, none, &with_spot, FIGHTER_CRY.cooldown, ~0u) == 0);
    CHECK(count(&voice, lucky, &with_spot, STEP, ~0u) == 0); /* the pause of the spot holds the cry back */
    voice = (FighterVoice){0};
    CHECK(count(&voice, lucky, &with_spot, STEP, FIGHTER_CUE_CRY) == 1 && voice.cooldown == FIGHTER_CRY.cooldown);
}

int main(void) {
    check_steps();
    check_jumps();
    check_attacks();
    check_quips();
    check_both();
    check_sight();
    check_cry();
    return 0;
}
