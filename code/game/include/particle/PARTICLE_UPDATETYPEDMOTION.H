#ifndef PARTICLE_PARTICLE_UPDATETYPEDMOTION_H
#define PARTICLE_PARTICLE_UPDATETYPEDMOTION_H
#include "COMMON/BALLISTICPARAMS.H"
void Particle_SteerSoundTrackingParticle(void *, f32);                      /* extern */
void Particle_SteerHoming(void *, f32);                      /* extern */
extern void Particle_PlayAttachedSound(void *soundParticle, s32 soundId);

#include "TYPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
void Particle_DispatchOwnerContactLinks(Shared_Particle *actor);
void Particle_UpdateTargetedAcceleration(Shared_Particle *particle, f32 frameStep);
void Particle_UpdateTypedMotion(Shared_Particle *particle, f32 frameStep);
#endif
