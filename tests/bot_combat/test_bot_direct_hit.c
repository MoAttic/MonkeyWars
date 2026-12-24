/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A projectile that strikes an actor hurts it by the factor of the body part in the hit record the sweep just filled. */
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/VECTOR4F.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "test_check.h"

#include <string.h>

extern void Events_ApplyDamageEvent(LevelActor *source, LevelActor *target, s32 kind, CVector3 position,
                                    Shared_DamageParameters params, s32 falloff, s32 knockback, s32 flags);

enum { DAMAGE = 1000, BODY_PART = 3, ORDINARY_SHOT = 50 };

static LevelActor victim;
static Shared_Particle shot;
static EffectEntry effect;
static int hooks, dealt;

static void record_damage(LevelActor *actor, struct Dest *state, CDamageInfo *damage)
{
    Test_Check(actor == &victim && state == &victim.behavior, "the hook of the struck actor runs");
    dealt = damage->m_Hits;
    ++hooks;
}

/** Strikes the actor on a body part with a damage factor and returns the damage its hook received. */
static int strike(f32 factor)
{
    static s32 definition = 1;
    const Shared_DamageParameters params = {.radius = 256, .damage = DAMAGE};
    const CVector3 position = {10.0f, 0.0f, 0.0f};

    memset(&victim, 0, sizeof victim);
    memset(&shot, 0, sizeof shot);
    memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
    victim.kind = 1;
    victim.type = 1;
    victim.definition = &definition;
    victim.scale = (CVector3){1.0f, 1.0f, 1.0f};
    victim.behavior.hit = record_damage;
    shot.inst.kind = 2;
    shot.inst.type = ORDINARY_SHOT;
    shot.inst.pos = position;
    shot.desc = &effect;
    g_currentActorInstance.actor = &victim;
    g_currentActorInstance.matrixIndex = BODY_PART;
    g_currentActorInstance.bounds.factor = factor;
    hooks = dealt = 0;
    Events_ApplyDamageEvent(&victim, (LevelActor *)&shot, 2, position, params, 1, 0, 0);
    return dealt;
}

int main(void)
{
    Test_Check(strike(1.0f) == DAMAGE && hooks == 1, "a hit on an ordinary body part deals its full damage");
    Test_Check(strike(2.0f) == 2 * DAMAGE && hooks == 1, "a hit on a weak body part deals more");
    Test_Check(strike(0.5f) == DAMAGE / 2 && hooks == 1, "a hit on a guarded body part deals less");
    Test_Check(strike(0.0f) == 0 && hooks == 0, "a hit on a closed shield deals nothing");
    puts("bot_direct_hit: ok");
    return 0;
}
