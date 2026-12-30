#ifndef PARTICLE_PARTICLE_RELEASEOWNERLISTONEEFFECTS_H
#define PARTICLE_PARTICLE_RELEASEOWNERLISTONEEFFECTS_H
#include "COMMON/PARTICLE_ATTACHMENT_AND_OWNER_VIEWS.H"
extern void Particle_FlagKind86ModeTwo(void *owner, s32 mode);
extern void Particle_CaptureSharedTrailState(void *owner);
extern s32 Particle_MapEventTenToZero(s32 event);
extern void Particle_InitializeObjectLinks(void *owner);
struct Shared_Particle;
struct GameplayCamera;
extern float Particle_CameraScale(struct Shared_Particle *particle, float depth, struct GameplayCamera *camera);

#include "TYPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct EffectSystem;
void Particle_ApplyDirectionalAcceleration(Shared_Particle *particle);
s32 Particle_CountOwnerListOneEffects(struct EffectSystem *effectSystem, void *ownerAddress);
void Particle_DispatchActorContactEvents(void *actor);
void Particle_DispatchParticleContactEvents(void *particle);
void Particle_DispatchSpatialContactEvents(void *particle);
void *Particle_GetLastSpawnedEffect(struct EffectSystem *effectSystem);
void Particle_InitializeAttachmentsAndSound(Shared_Particle *actor, EffectEntry *parameters);
void Particle_ReleaseObjectAndSound(void *object);
void Particle_ReleaseOwnerListOneEffects(struct EffectSystem *effectSystem, void *ownerAddress);
#endif
