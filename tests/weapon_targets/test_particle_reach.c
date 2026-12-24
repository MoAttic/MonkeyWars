/* SPDX-License-Identifier: GPL-3.0-or-later */
/* InstHdr_GetActorReach of a particle: the reach comes from the physics part of its own effect record in the effect pack.
 * The owner the effect was keyed to has no say in it, whatever that owner holds. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <stddef.h>
#include <string.h>

extern f32 InstHdr_GetActorReach(LevelActor *object);

enum { KIND_PARTICLE = 2, REACH_20 = 0x41A0, REACH_200 = 0x4348, OTHER = 0x3F80 };

/* An effect pack of one section. A reference of 0 means no part, so the section starts with a word nothing names. */
static struct {
    u32 sections, offset, end;
    u32 unused;
    struct EffectMotion ice, spark;
} pack;

static SharedPlayer owner;

static struct EffectMotion physics(u16 reach)
{
    return (struct EffectMotion){.bounceEnergy = OTHER, .groundFriction = OTHER, .airFriction = OTHER,
                                 .waterFriction = OTHER, .acceleration = OTHER, .speedLimit = OTHER,
                                 .collisionReach = reach};
}

static f32 reach_of(struct EffectEntry *effect, void *effect_owner)
{
    static ActorDefinitionHeader definition;
    static Shared_Particle particle;

    memset(&definition, 0, sizeof definition);
    memset(&particle, 0, sizeof particle);
    particle.inst.kind = KIND_PARTICLE;
    particle.inst.definition = &definition;
    particle.desc = effect;
    particle.effectOwnerId = effect_owner;
    return InstHdr_GetActorReach((LevelActor *)&particle);
}

static void test_particles(void)
{
    const u32 section = offsetof(typeof(pack), unused);
    struct EffectEntry ice = {.physicsRef = offsetof(typeof(pack), ice) - section};
    struct EffectEntry spark = {.physicsRef = offsetof(typeof(pack), spark) - section};

    pack.sections = 1;
    pack.offset = section;
    pack.end = sizeof pack;
    pack.ice = physics(REACH_20);
    pack.spark = physics(REACH_200);
    g_world.batchSlotPool.resource = &pack;

    Test_Check(reach_of(&ice, &owner) == 20.0f, "a particle reaches as far as its effect says");
    Test_Check(reach_of(&spark, &owner) == 200.0f, "another effect has its own reach");
    memset(&owner, 0xFF, sizeof owner);
    Test_Check(reach_of(&ice, &owner) == 20.0f, "the owner's bytes do not change the reach");
    Test_Check(reach_of(&ice, nullptr) == 20.0f, "an effect without an owner keeps its reach");
}

static void test_actors(void)
{
    static union {
        s32 kind;
        f32 values[64];
    } definition;
    static LevelActor actor;

    actor.kind = 1;
    actor.definition = &definition;
    definition.kind = 4;
    definition.values[0x2C / 4] = 7.0f;
    definition.values[0x18 / 4] = 9.0f;
    Test_Check(InstHdr_GetActorReach(&actor) == 7.0f, "an actor's reach is its definition's");
    definition.kind = 5;
    Test_Check(InstHdr_GetActorReach(&actor) == 9.0f, "a kind 5 definition keeps its reach in its own field");
    definition.kind = 0;
    Test_Check(InstHdr_GetActorReach(&actor) == 0.0f, "a prop has no reach");
}

int main(void)
{
    test_particles();
    test_actors();
    puts("particle_reach: ok");
    return 0;
}
