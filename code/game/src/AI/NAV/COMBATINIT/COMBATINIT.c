#include "include_asm.h"
#include "COMMON/SELF.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "AI/NAV/COMBATINIT.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"

/* 802106E0_15.CPP */
#if !(defined(VERSION_DE))
void Nav_InitRangedCombat(CloseAttackActor *actor) {
#if __SIZEOF_POINTER__ > 4
    CloseAttackActor *level1 = GUEST_GET(actor->self, CloseAttackActor *);
#else
#line 12
    CloseAttackActor *level1 = actor->self;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    CloseAttackBrain *inner = GUEST_GET(level1->brain, CloseAttackBrain *);
#else
#line 13
    CloseAttackBrain *inner = level1->brain;
#endif
#line 14
    s32 r1, r2, r3;

    inner->state = 0;
    Scaled_ResetBehaviorState(inner);

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 12;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;

    r3 = Graphu64_NextRandom();
    inner->fireTimer = -1;
    inner->frames = 0;
    inner->visible = 0;
    inner->distance = r3 % 250000 + 360000;
}

void Nav_InitCloseCombat(CloseAttackActor *actor) {
#if __SIZEOF_POINTER__ > 4
    CloseAttackActor *level1 = GUEST_GET(actor->self, CloseAttackActor *);
#else
#line 33
    CloseAttackActor *level1 = actor->self;
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    CloseAttackBrain *inner = GUEST_GET(level1->brain, CloseAttackBrain *);
#else
#line 34
    CloseAttackBrain *inner = level1->brain;
#endif
#line 35
    s32 r1, r2, r3;

    inner->state = 0;

    r1 = Graphu64_NextRandom();
    inner->timer = r1 % 4 + 2;

    r2 = Graphu64_NextRandom();
    inner->pattern = r2 % 2;

    r3 = Graphu64_NextRandom();
    inner->distance = r3 % 32400 + 10000;

    Scaled_ResetBehaviorState(inner);

    inner->frames = 0;
    inner->visible = 0;
    inner->fireTimer = -1;
}

void Nav_InitVisiblePursuit(CloseAttackActor *actor) {
#if __SIZEOF_POINTER__ > 4
    CloseAttackActor *level1 = GUEST_GET(actor->self, CloseAttackActor *);
#else
#line 56
    CloseAttackActor *level1 = actor->self;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
    CloseAttackBrain *inner = GUEST_GET(level1->brain, CloseAttackBrain *);
#else
#line 57
    CloseAttackBrain *inner = level1->brain;
#endif
#line 58
    s32 r1, r2;

    inner->state = 0;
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

void Nav_InitPursuitStrafeDe(CloseAttackActor *actor) {
    CloseAttackBrain *brain = actor->self->brain;
    brain->state = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
}
#endif

#if defined(VERSION_DE)
void Nav_InitRangedCombatDe(CloseAttackActor *actor) {
    CloseAttackBrain *brain = actor->self->brain;
    brain->state = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
    brain->distance = Graphu64_NextRandom() % 250000 + 360000;
    brain->fireTimer = -1;
    brain->frames = 0;
    brain->visible = 0;
}
#endif

#if defined(VERSION_DE)
void Nav_InitCloseCombatDe(CloseAttackActor *actor) {
    CloseAttackBrain *brain = actor->self->brain;
    brain->state = 0;
    brain->timer = Graphu64_NextRandom() % 4 + 2;
    brain->pattern = Graphu64_NextRandom() % 2;
    brain->distance = Graphu64_NextRandom() % 32400 + 10000;
    Scaled_ResetBehaviorState(brain);
    brain->frames = 0;
    brain->visible = 0;
    brain->fireTimer = -1;
}
#endif

#if defined(VERSION_DE)
void Nav_InitVisiblePursuitDe(CloseAttackActor *actor) {
    CloseAttackBrain *brain = actor->self->brain;
    brain->state = 0;
    Scaled_ResetBehaviorState(brain);
    brain->timer = Graphu64_NextRandom() % 4 + 12;
    brain->pattern = Graphu64_NextRandom() % 2;
}
#endif

#if defined(VERSION_DE)
unsigned char g_CombatinitTrailingBytes[12] = { 0xAD, 0x20, 0x00, 0x08, 0x8C, 0xE5, 0x00, 0x00, 0x24, 0xE7, 0x00, 0x04 };
#endif
