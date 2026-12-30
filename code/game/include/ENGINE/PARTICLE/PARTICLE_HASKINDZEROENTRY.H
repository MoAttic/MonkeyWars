#ifndef ENGINE_PARTICLE_PARTICLE_HASKINDZEROENTRY_H
#define ENGINE_PARTICLE_PARTICLE_HASKINDZEROENTRY_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"

void Particle_HandlePlayerContact(void *particle, void *player);
s32 Particle_HasKindOneEntry(LevelActor *obj);
s32 Particle_HasKindTwoEntry(LevelActor *obj);
s32 Particle_HasKindZeroEntry(LevelActor *obj);
#endif
