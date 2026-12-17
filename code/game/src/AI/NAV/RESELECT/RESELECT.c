#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SELF.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORREC.H"
#include "TYPES.H"
#include "include_asm.h"
#include "GAME/ATTACK_SELECTWEIGHTEDATTACKBEHAVIOR.H"

s32 Reselect_ChooseWeightedAttackBehavior(WeightSource *weights);
extern s32 Scaled_SetBehaviourState(void *, s32);

/* Reconsider an existing attack on one of four signed random remainders. */
void ReselectCloseAttack(void *brainAddress) {
    CloseAttackBrain *brain = brainAddress;
    WeightSource *weights;
    s32 selectedState;
    if (Graphu64_NextRandom() % 4 == 1) {
#if __SIZEOF_POINTER__ > 4
        weights = (WeightSource *)(&(GUEST_GET((GUEST_GET(brain->player, Player *))->definition, ActorDefinitionHeader *))->flags);
#else
#line 18
        weights = (WeightSource *)(&((ActorDefinitionHeader *)((Player *)brain->player)->definition)->flags);
#endif
#line 19
        selectedState = Reselect_ChooseWeightedAttackBehavior(weights);
        brain->combat = selectedState;
        Scaled_SetBehaviourState(brainAddress, selectedState);
    }
}

s32 Reselect_ChooseWeightedAttackBehavior(WeightSource *weights) {
    s32 first;
    s32 second;
    s32 third;
    s32 first_end;
    s32 second_end;
    s32 total;
    s32 value;

    first = (s32)weights->first;
    second = (s32)weights->second;
    third = (s32)weights->third;
    first_end = 0;
    if (first > 0) {
        first_end = first;
    }
    second_end = 0;
    if (second > 0) {
        second_end = first_end + second;
    }
    total = first + second + third;
    if (total == 0) {
        return 3;
    }
    value = (Graphu64_NextRandom() % total) + 1;
    if (first_end < value) {
        if (second_end >= value) {
            return 4;
        }
        return 3;
    }
    return 5;
}

#if defined(VERSION_EU_X)
unsigned int k_ReselectPrologueInstructionWordsEuX[3] = {
    0x3C128014, 0x265212A4, 0xAFBF001C,
};
#endif

#if defined(VERSION_EU)
unsigned int func_8020DDF4_eu_padding_E9F4[3] = {
    0x8E220304, 0x10400012, 0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned int w0[1];
    unsigned char b4[8];
} k_ReselectPrologueInstructionWordsUsRev1 = {
    {0x3C128014},
    {0x64, 0xB3, 0x52, 0x26, 0x1C, 0x00, 0xBF, 0xAF},
};
#endif
