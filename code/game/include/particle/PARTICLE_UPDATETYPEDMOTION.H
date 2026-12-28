#ifndef PARTICLE_PARTICLE_UPDATETYPEDMOTION_H
#define PARTICLE_PARTICLE_UPDATETYPEDMOTION_H
#include "COMMON/BALLISTICPARAMS.H"
void Particle_SteerSoundTrackingParticle(void *, f32);                      /* extern */
void Particle_SteerHoming(void *, f32);                      /* extern */
extern void Particle_PlayAttachedSound(void *soundParticle, s32 soundId);
#endif
