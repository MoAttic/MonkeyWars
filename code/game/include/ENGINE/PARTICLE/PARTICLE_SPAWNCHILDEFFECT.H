#ifndef ENGINE_PARTICLE_PARTICLE_SPAWNCHILDEFFECT_H
#define ENGINE_PARTICLE_PARTICLE_SPAWNCHILDEFFECT_H
#include "TYPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"

void Particle_FinishActorEffects(void *actorStorage);
void Particle_SpawnChildEffect(Shared_Particle *actor, s32 model, s32 spawnMode, s32 flags);
#endif
