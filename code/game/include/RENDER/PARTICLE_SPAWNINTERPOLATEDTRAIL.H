#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_PARTICLE_SPAWNINTERPOLATEDTRAIL_H
#define RENDER_PARTICLE_SPAWNINTERPOLATEDTRAIL_H
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "COMMON/SHAREDPLAYER.H"
struct ResourcePayloadSizeView {
    void *payload;
#line 15
    s32 byteCount;
};
/* Only the leading magic and method word of a resource payload is read, at offset 0. */
struct RncCompressedResourceHeaderView {
    s32 magicAndMethod;
};
struct Shared_Particle;
extern float Particle_GetConditionalFirstValue(struct Shared_Particle *effect);
extern s32 Particle_RandomInclusiveCount(s32 maximumCount);
extern f32 Particle_GetConditionalSecondValue(struct Shared_Particle *effect);
extern void Particle_AdvanceRandomWhenNonzero(f32 value);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
void Particle_AverageOwnerEffectPositions(EffectSystem *effectSystem, void *ownerId, CVector3 *averagePositionOut);
void Particle_FindNearestForeignEffectDistance(EffectSystem *effectSystem, LevelActor *actor, f32 *distanceOut);
void Particle_SpawnInterpolatedTrail(Shared_Particle *actor);
void Particle_UpdateMatrix(Shared_Particle *particle);
#endif
