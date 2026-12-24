/* SPDX-License-Identifier: GPL-3.0-or-later */
/* An explosion belongs to whoever fired the shot: a child effect takes the owner, the spawn count and the target of its
 * parent, and starts at the parent's own offset. The real function runs, the calls it makes are recorded here. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <string.h>

enum { EXPLOSION = 77, FRAME = -8, USE_HIT_DIRECTION = 0x10 };

extern void Particle_SpawnChildEffect(Shared_Particle *actor, s32 model, s32 spawnMode, s32 flags);

Shared_World g_world;
CollisionResult g_currentActorInstance;
CollisionResult *g_collisionCurrentActor = &g_currentActorInstance;

static struct {
    void *source, *owner, *target;
    s32 *count;
    s32 kind, frame;
    CVector3 position, direction;
} spawned;
static f32 roll;

s32 Particle_SpawnEffectGroup(struct EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget, s32 kind,
                              CVector3 inheritedVelocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 requestedMode,
                              s32 spawnFlags)
{
    (void)rotation; (void)aim; (void)spawnFlags;
    Test_Check((void *)sys == (void *)&g_world.batchSlotPool, "the effect is spawned in the effect pool of the world");
    spawned.source = source;
    spawned.owner = owner;
    spawned.count = refCount;
    spawned.target = followTarget;
    spawned.kind = kind;
    spawned.frame = requestedMode;
    spawned.position = pos;
    spawned.direction = inheritedVelocity;
    return 1;
}
CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *direction)
{
    (void)direction;
    return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
}
void BuildRollMatrix(f32 *matrix, f32 angle)
{
    memset(matrix, 0, 16 * sizeof *matrix);
    roll = angle;
}
void Graphu64_TransformPoint(void *matrix, void *in, void *out) { (void)matrix; memcpy(out, in, sizeof(CVector3)); }
f32 *Particle_ParentTransform(Shared_Particle *particle, struct GameplayCamera *camera) { (void)particle; (void)camera; return 0; }
void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b) { *out = (CVector3){a->x + b->x, a->y + b->y, a->z + b->z}; }

static bool same(CVector3 a, CVector3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

int main(void)
{
    static LevelActor shooter, victim;
    static Shared_Particle shot;
    static EffectEntry effect;
    s32 count = 1;

    shot.inst.kind = 2;
    shot.inst.pos = (CVector3){10.0f, 20.0f, 30.0f};
    shot.inst.velocity = (CVector3){0.0f, 0.0f, 5.0f};
    shot.desc = &effect;
    shot.owner = &shooter;
    shot.ownerId = &count;
    shot.target = &victim;

    Particle_SpawnChildEffect(&shot, EXPLOSION, FRAME, 1);
    Test_Check(spawned.source == &shot && spawned.kind == EXPLOSION && spawned.frame == FRAME, "the shot spawns its explosion");
    Test_Check(spawned.owner == &shooter, "the explosion belongs to the shooter");
    Test_Check(spawned.count == &count, "the explosion counts on the counter of the shot");
    Test_Check(spawned.target == &victim, "the explosion follows the target of the shot");
    Test_Check(same(spawned.position, shot.inst.pos), "a shot with no offset explodes where it is");
    Test_Check(same(spawned.direction, shot.inst.velocity), "the explosion inherits the velocity");

    shot.rot = (CVector3){1.0f, 2.0f, 0.75f};
    shot.rotSpeed = (CVector3){9.0f, 9.0f, 9.0f};
    effect.flags = USE_HIT_DIRECTION;
    g_currentActorInstance.direction = (CVector3){0.0f, -1.0f, 0.0f};
    Particle_SpawnChildEffect(&shot, EXPLOSION, FRAME, 1);
    Test_Check(same(spawned.position, (CVector3){9.0f, 18.0f, 30.0f}), "the offset is the first two values of the shot's rotation");
    Test_Check(roll == 0.75f, "the third value turns the offset");
    Test_Check(same(spawned.direction, g_currentActorInstance.direction), "an effect that asks for it takes the direction of the hit");
    Test_Check(g_collisionCurrentActor == &g_currentActorInstance, "the hit record is current again");
    puts("bot_child_effect: ok");
    return 0;
}
