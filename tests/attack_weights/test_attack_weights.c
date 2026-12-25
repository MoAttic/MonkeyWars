/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The weighted attack choice over an actor definition. Both callers, Attack_SelectWeightedAttackBehavior and
 * ReselectCloseAttack, reach the weights through the player. A 64-bit build places the definition above the 4 GiB line, so
 * a pointer read as 32 bits faults. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORREC.H"
#include "GAME/ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR.H"
#include "test_check.h"

#include <stdint.h>
#include <sys/mman.h>

void ReselectCloseAttack(void *brain);

static void *state_brain;
static s32 state_set;

/* Every draw is 1: it passes the one in four gate of the reselect, and a total of 1 makes it pick the one weight. */
s32 Graphu64_NextRandom(void)
{
    return 1;
}

s32 Scaled_SetBehaviourState(void *brain, s32 state)
{
    state_brain = brain;
    state_set = state;
    return 0;
}

int main(void)
{
    static const struct {
        f32 first, second, third;
        s32 behaviour;
    } cases[] = {{1, 0, 0, 5}, {0, 1, 0, 4}, {0, 0, 1, 3}, {0, 0, 0, 3},
                 /* negative weights, alone or cancelling the total, fall to the last behaviour */
                 {-1, -1, -1, 3}, {5, -5, 0, 3}, {-5, 1, 0, 3}};
    static SharedPlayer player;
    static AiController brain;

#if UINTPTR_MAX > UINT32_MAX
    WeightSource *weights = mmap((void *)(uintptr_t)0x200000000ull, sizeof *weights, PROT_READ | PROT_WRITE,
                                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    Test_Check(weights != MAP_FAILED && (uintptr_t)weights > UINT32_MAX, "the definition sits above the 4 GiB line");
#else
    static WeightSource definition;
    WeightSource *weights = &definition;
#endif
    player.actor.definition = weights;
    brain.player = &player;

    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        weights->first = cases[i].first;
        weights->second = cases[i].second;
        weights->third = cases[i].third;

        brain.combat = 0;
        state_brain = 0;
        state_set = 0;
        Attack_SelectWeightedAttackBehavior(&brain);
        Test_Check(brain.combat == cases[i].behaviour && state_set == cases[i].behaviour && state_brain == &brain,
                   "the attack picks the behaviour of the weights");

        brain.combat = 0;
        state_brain = 0;
        state_set = 0;
        ReselectCloseAttack(&brain);
        Test_Check(brain.combat == cases[i].behaviour && state_set == cases[i].behaviour && state_brain == &brain,
                   "the reselect picks the behaviour of the weights");
    }
    return 0;
}
