/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The size of a particle: its base offset, height and radius come from the definition every particle shares. The real pool
 * setup hands that definition out, so under AddressSanitizer a definition shorter than what the readers read fails here. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "test_check.h"

#include <string.h>

int Runner_BotPilot(void) { return 0; }

extern f32 InstHdr_GetActorBaseOffset(void *actor);
extern f32 Gobjinst_GetActorHeight(LevelActor *actor);
extern f32 Gobjinst_GetActorRadius(LevelActor *actor);
extern void Batch_InitSlotPool(SlotPool *pool, void *resource);
extern void Particle_InitializeObjectLinks(void *particle);

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

enum { KIND_ACTOR = 1, KIND_PARTICLE = 2, KIND_OTHER = 4, DEFINITION_WITHOUT_OFFSET = 5 };

static void test_pool_particle(void)
{
    static u32 pack[4];
    static SlotPool pool;
    LevelActor *object = (LevelActor *)&pool.effects[0];

    Batch_InitSlotPool(&pool, pack);
    Test_Check(object->kind == KIND_PARTICLE, "the pool hands out particles");
    Test_Check(object->definition == &g_particleActorDefinition, "a pool particle has the shared definition");
    Test_Check(InstHdr_GetActorBaseOffset(object) == 0.0f, "a particle starts at its own position");
    Test_Check(Gobjinst_GetActorHeight(object) == 0.0f, "a particle has no height");
    Test_Check(Gobjinst_GetActorRadius(object) == 0.0f, "a particle has no radius");

    /* Each reader reads its own field of the record. */
    g_particleActorDefinition.radius = 3.0f;
    g_particleActorDefinition.height = 5.0f;
    g_particleActorDefinition.baseOffset = 7.0f;
    Test_Check(InstHdr_GetActorBaseOffset(object) == 7.0f, "the base offset is the definition's");
    Test_Check(Gobjinst_GetActorHeight(object) == 5.0f, "the height is the definition's");
    Test_Check(Gobjinst_GetActorRadius(object) == 3.0f, "the radius is the definition's");
    memset(&g_particleActorDefinition, 0, sizeof g_particleActorDefinition);
}

static void test_linked_particle(void)
{
    static Shared_Particle particle;

    Particle_InitializeObjectLinks(&particle);
    Test_Check(particle.inst.definition == &g_particleActorDefinition, "a linked particle has the shared definition");
    Test_Check(InstHdr_GetActorBaseOffset(&particle) == 0.0f, "a linked particle starts at its own position");
}

static void test_other_objects(void)
{
    static ParticleActorDefinition definition;
    static LevelActor actor;

    definition.baseOffset = 9.0f;
    actor.definition = &definition;
    actor.eyeHeight = 11.0f;
    actor.kind = KIND_ACTOR;
    Test_Check(InstHdr_GetActorBaseOffset(&actor) == 11.0f, "a level actor's base offset is its own");
    actor.kind = KIND_OTHER;
    Test_Check(InstHdr_GetActorBaseOffset(&actor) == 9.0f, "a kind 0 definition holds the base offset");
    definition.header.kind = DEFINITION_WITHOUT_OFFSET;
    Test_Check(InstHdr_GetActorBaseOffset(&actor) == 0.0f, "another definition kind has no base offset");
}

int main(void)
{
    test_pool_particle();
    test_linked_particle();
    test_other_objects();
    puts("particle_extent: ok");
    return 0;
}
