#ifndef ENGINE_PARTICLE_H
#define ENGINE_PARTICLE_H
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
extern void Particle_DrawModel(struct Shared_Particle *particle, GameplayCamera *view);

#include "TYPES.H"
void Particle_Update(Shared_Particle *particle, f32 frameStep);
#endif
