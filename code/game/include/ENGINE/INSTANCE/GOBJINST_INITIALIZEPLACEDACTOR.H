#ifndef ENGINE_INSTANCE_GOBJINST_INITIALIZEPLACEDACTOR_H
#define ENGINE_INSTANCE_GOBJINST_INITIALIZEPLACEDACTOR_H
#include "COMMON/OBJB.H"
extern void Gobjinst_InitializePlacedActor(void *obj, LevelPlacedActorRecord *rec, void *mode, s32 index);
extern void Gobjinst_PrefetchPlacedActor(LevelPlacedActorRecord *rec, void **pins, s32 *pinCount);
#endif
