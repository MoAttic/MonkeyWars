#include "include_asm.h"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SELF.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "AI/NAV/COMBATINIT.H"
#include "ENGINE/GRAPHU64_MATH.H"

/* 802106E0_15.CPP */
#if !(defined(VERSION_DE))
void Nav_InitRangedCombat(SharedPlayer *actor) {
    SharedPlayer *level1 = ((SharedPlayer *)(actor->actor.behavior.animation));
#line 13
    AiController *inner = ((AiController *)(level1->aiController));
#line 14
    s32 r1, r2, r3;

    inner->handlerIndex = 0;
    Scaled_ResetBehaviorState(inner);

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 12;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;

    r3 = Graphu64_NextRandom();
    inner->jumpTimer = -1;
    inner->frames = 0;
    inner->visible = 0;
    inner->distance2E0 = r3 % 250000 + 360000;
}

void Nav_InitCloseCombat(SharedPlayer *actor) {
    SharedPlayer *level1 = ((SharedPlayer *)(actor->actor.behavior.animation));
#line 34
    AiController *inner = ((AiController *)(level1->aiController));
#line 35
    s32 r1, r2, r3;

    inner->handlerIndex = 0;

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 2;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;

    r3 = Graphu64_NextRandom();
    inner->distance2E0 = r3 % 32400 + 10000;

    Scaled_ResetBehaviorState(inner);

    inner->frames = 0;
    inner->visible = 0;
    inner->jumpTimer = -1;
}

void Nav_InitVisiblePursuit(SharedPlayer *actor) {
    SharedPlayer *level1 = ((SharedPlayer *)(actor->actor.behavior.animation));
#line 57
    AiController *inner = ((AiController *)(level1->aiController));
#line 58
    s32 r1, r2;

    inner->handlerIndex = 0;
    Scaled_ResetBehaviorState(inner);

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 12;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;
}
#endif

#if defined(VERSION_US)
unsigned int func_80212610_eu_padding_13264[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_US)
char s_CombatinitSFXPLAText[8] =
    "!SFX_PLA";
#endif

/* 802106E0_9.CPP */
#if defined(VERSION_DE)
#include "COMMON/SELF.H"

void Nav_InitPursuitStrafeDe(SharedPlayer *actor) {
    AiController *brain = ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
}
#endif

#if defined(VERSION_DE)
void Nav_InitRangedCombatDe(SharedPlayer *actor) {
    AiController *brain = ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
    brain->distance2E0 = Graphu64_NextRandom() % 250000 + 360000;
    brain->jumpTimer = -1;
    brain->frames = 0;
    brain->visible = 0;
}
#endif

#if defined(VERSION_DE)
void Nav_InitCloseCombatDe(SharedPlayer *actor) {
    AiController *brain = ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
    brain->handlerIndex = 0;
    brain->timer = Graphu64_NextRandom() % 4 + 2;
    brain->pattern = Graphu64_NextRandom() % 2;
    brain->distance2E0 = Graphu64_NextRandom() % 32400 + 10000;
    Scaled_ResetBehaviorState(brain);
    brain->frames = 0;
    brain->visible = 0;
    brain->jumpTimer = -1;
}
#endif

#if defined(VERSION_DE)
void Nav_InitVisiblePursuitDe(SharedPlayer *actor) {
    AiController *brain = ((SharedPlayer *)actor->actor.behavior.animation)->aiController;
    brain->handlerIndex = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
}
#endif

#if defined(VERSION_DE)
unsigned char g_CombatinitTrailingBytes[12] = { 0xAD, 0x20, 0x00, 0x08, 0x8C, 0xE5, 0x00, 0x00, 0x24, 0xE7, 0x00, 0x04 };
#endif
