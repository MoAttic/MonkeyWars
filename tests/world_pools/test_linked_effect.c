/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Particle_HitTarget sticks the effect a type 1007 hit spawned last to the bone it struck. The effect is the last one of the
 * world's particle pool, and only a type 1054 effect sticks. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

extern void Particle_HitTarget(void *particle);
extern void GraphU64_PackFixedMatrix(f32 *matrix, void *packed);

enum { TYPE_HIT = 1007, TYPE_STICKS = 1054, TYPE_OTHER = 1055, CHARACTER = 11, PLAYER_ACTOR = 0x300000, NONE = 0xFFFF };

/* An effect pack of one section. A reference of 0 means no part, so the section starts with a word nothing names. */
static struct {
    u32 sections, offset, end;
    u32 unused;
    struct Shared_ParticleEvents events;
} pack;

static struct ActorDefinitionFlagsView character = {.kind = CHARACTER};
static struct EffectEntry effect;
static PackedMatrixWords bone;
static SharedPlayer struck;
static Shared_Particle hit, spawned;

static bool near(CVector3 a, f32 x, f32 y, f32 z)
{
    return fabsf(a.x - x) < 0.01f && fabsf(a.y - y) < 0.01f && fabsf(a.z - z) < 0.01f;
}

/** Whether every byte of a particle is still zero. */
static bool untouched(const Shared_Particle *particle)
{
    const unsigned char *byte = (const unsigned char *)particle;
    for (size_t i = 0; i < sizeof *particle; ++i)
        if (byte[i] != 0) return false;
    return true;
}

static bool rides(const Shared_Particle *particle)
{
    return ((u32)particle->flags & (u32)PARTICLE_FLAG_RIDING) != 0u;
}

/** Hits a bone of a player, or none of them for -1, with nothing but the pool's last effect to act on. */
static void hit_player(Shared_Particle *last, int type, int bone_index)
{
    f32 identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

    memset(&g_world, 0, sizeof g_world);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_currentActorInstance, 0, sizeof g_currentActorInstance);
    memset(&struck, 0, sizeof struck);
    memset(&hit, 0, sizeof hit);
    memset(&spawned, 0, sizeof spawned);
    memset(&pack, 0, sizeof pack);
    pack.sections = 1;
    pack.offset = offsetof(typeof(pack), unused);
    pack.end = sizeof pack;
    for (int i = 0; i < 14; ++i)
        pack.events.particles[i] = pack.events.effects[i] = pack.events.sounds[i] = NONE;
    effect.impactRef = offsetof(typeof(pack), events) - offsetof(typeof(pack), unused);

    GraphU64_PackFixedMatrix(identity, &bone);
    struck.actor.kind = 1;
    struck.actor.type = 1;
    struck.actor.flags = PLAYER_ACTOR;
    struck.actor.definition = &character;
    struck.actor.alternateAnimationMatrices = &bone;
    g_currentActorInstance.actor = &struck.actor;
    g_currentActorInstance.matrixIndex = bone_index;
    g_currentActorInstance.origin = (CVector3){1.0f, 2.0f, 3.0f};
    g_currentActorInstance.direction = (CVector3){0.0f, 0.0f, 1.0f};
    g_currentActorInstance.point = (CVector3){4.0f, 5.0f, 6.0f};
    g_collisionCurrentActor = &g_currentActorInstance;

    hit.inst.type = TYPE_HIT;
    hit.desc = &effect;
    spawned.inst.type = (u16)type;
    g_world.batchSlotPool.resource = &pack;
    g_world.batchSlotPool.last = last;
    Particle_HitTarget(&hit);
}

int main(void)
{
    hit_player(&spawned, TYPE_STICKS, 0);
    Test_Check(near(spawned.rot, 4.0f, 5.0f, 6.0f), "the last effect takes the point of the hit");
    Test_Check(rides(&spawned) && spawned.target == &struck.actor,
               "the last effect rides the player it struck");
    Test_Check(near(spawned.attachmentPosition, 1.0f, -2.0f, -3.0f), "it sits on the bone, half a turn about its x axis");
    Test_Check(!rides(&hit), "the hit itself does not stick");

    hit_player(&spawned, TYPE_OTHER, 0);
    spawned.inst.type = 0;
    Test_Check(untouched(&spawned), "another type of effect does not stick");

    hit_player(&spawned, TYPE_STICKS, -1);
    spawned.inst.type = 0;
    Test_Check(untouched(&spawned), "a hit that struck no bone sticks nothing");

    hit_player(nullptr, TYPE_STICKS, 0);
    Test_Check(!rides(&hit), "a hit that spawned nothing sticks nothing");
    puts("linked_effect: ok");
    return 0;
}
