#ifndef COMMON_ACTOR_CALLS_H
#define COMMON_ACTOR_CALLS_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

/* Actor and instance functions that other units call. Each declaration repeats its definition. */
struct Dest;
typedef struct LevelActor LevelActor;
typedef struct LevelPlacedActorRecord LevelPlacedActorRecord;
typedef struct StaticObject StaticObject;
typedef struct CQuatern_t CQuatern;

extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern void GameObject_ResetActorMotion(void *levelActor);
extern CQuatern Gobjinst_BuildActorAimQuaternion(char *actor);
extern CQuatern Gobjinst_BuildActorDirectionTilt(LevelActor *input);
extern void Gobjinst_BuildActorTransform(struct LevelActor *levelActor, struct Dest *unusedBehavior);
extern s32 Gobjinst_GetModelRenderMode(void *typedActor);
extern void Gobjinst_InitializePlacedActor(void *actorStorage, LevelPlacedActorRecord *placement, void *mode,
                                           s32 index);
extern s32 Gobjinst_RequestAnimationKind(void *a, s32 c, s32 flag);
extern f32 Gobjinst_UpdateActorController(LevelActor *base, f32 frameStep);
extern void Gobjinst_UpdateActorRootDisplacement(LevelActor *actor, f32 frameStep);
extern s32 InstHdr_CanActorReceiveInteraction(LevelActor *actor);
extern int InstHdr_GetActorMotionIndex(void *record);
extern int InstHdr_GetActorType(void *prop);
extern void Simpinst_UpdateModelAndScale(void *staticObject);
extern void Simple_DrawCachedModel(StaticObject *obj);
#endif
