#ifndef INSTHDR_INSTHDR_GETACTORSHADOWRADIUS_H
#define INSTHDR_INSTHDR_GETACTORSHADOWRADIUS_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROBE.H"
extern const unsigned int k_InsthdrGetactorshadowradiusTrailingBytes[1];
extern f32 InstHdr_GetActorShadowRadius(LevelActor *actor);
extern f32 InstHdr_GetInactiveActorHeight(LevelActor *actor);
extern float InstHdr_GetTypeOneResourceValue50(void *object);
extern void InstHdr_ProjectPositionToActorGround(void *actor, void *, void *);
extern void *InstHdr_GetTypeOneItemValue(void *actorStorage);
extern f32 InstHdr_GetActorTargetHeight(u8 *);
extern int InstHdr_GetActorMotionFlags(void *levelActor);
extern float InstHdr_ReturnUnusedActorFloat(void);
extern f32 InstHdr_GetActorTriangleTopOffset(void *);
extern f32 InstHdr_GetActorTriangleBottomOffset(void *);
extern s32 InstHdr_HasTypeOneFlagOne(void *actorStorage);
extern s32 InstHdr_IsActorControllerActive(char *actor);
extern int InstHdr_IsDefinitionKindOne(LevelActor *actor);
extern int InstHdr_UsesDefaultDefinitionHandling(LevelActor *source);

#include "TYPES.H"
void *InstHdr_FindActorModelEntry(void *actorStorage);
int InstHdr_GetActorMotionState(void *levelActor);
f32 InstHdr_GetActorReach(LevelActor *object);
void InstHdr_GetActorTargetOffset(u8 *player, void *vector);
float InstHdr_GetActorTerritoryRadius(void *object);
void *InstHdr_GetEnabledItemValue(void *actorStorage);
f32 InstHdr_GetModelRecordValue20(void *actorStorage);
float InstHdr_GetShadowGroundHeight(LevelActor *object, s32 mode);
s32 InstHdr_HasEnabledMotionHooks(void *actor);
unsigned int InstHdr_UsesGroundRotation(char *object);
#endif
