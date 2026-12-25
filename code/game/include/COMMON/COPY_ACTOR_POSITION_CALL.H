#ifndef COMMON_COPY_ACTOR_POSITION_CALL_H
#define COMMON_COPY_ACTOR_POSITION_CALL_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

/* On its own, because COMMON/APPROACHLOCATION.H turns this name into a macro. */
typedef struct Triple Triple;
typedef struct TrackerAimActorView TrackerAimActorView;

extern void InstHdr_CopyActorPositionAndModel(TrackerAimActorView *levelActor, struct Triple t, CVector3 *positionOut,
                                              void **modelOut, s32 unused6, s32 unused7);
#endif
