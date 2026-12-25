#ifndef COMMON_ACTOR_HEIGHT_CALL_H
#define COMMON_ACTOR_HEIGHT_CALL_H
#include "TYPES.H"

/* On its own, because other units and COMMON/BALLISTICPARAMS.H still declare this function with other types. */
typedef struct LevelActor LevelActor;

extern f32 Gobjinst_GetActorHeight(LevelActor *actor);
#endif
