#ifndef ENGINE_PARTICLE_PARTICLE_UPDATESYSTEM_H
#define ENGINE_PARTICLE_PARTICLE_UPDATESYSTEM_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "PORT/PARTICLE_PASS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"

void Particle_DrawRenderList(EffectSystem *world, GameplayCamera *view);
void Particle_DrawRenderListPass(EffectSystem *world, GameplayCamera *view, ParticlePass pass);
void Particle_MarkCrowdedActor(s32 unused, Shared_Particle *actor, Shared_Particle **others, s32 count);
void Particle_ReleaseOwnerEmitters(EffectSystem *world, void *owner);
void Particle_RetireOwnedActors(EffectSystem *world, void *owner);
/**
 * Places every particle that rides a target or its owner, and grows the ribbons that follow particles by one point. It runs
 * once a tick, after the poses it reads and whether or not a picture shows the tick. A draw finds them placed and grows none.
 *
 * @param world The particle system of the world.
 */
void Particle_StepAttachments(EffectSystem *world);
void Particle_UpdateSystem(EffectSystem *world);
#endif
