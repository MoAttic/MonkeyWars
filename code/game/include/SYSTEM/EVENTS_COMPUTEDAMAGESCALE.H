#ifndef SYSTEM_EVENTS_COMPUTEDAMAGESCALE_H
#define SYSTEM_EVENTS_COMPUTEDAMAGESCALE_H
#include "COMMON/TARGET.H"
#include "COMMON/BOX_CONTACT.H"
#include "SYSTEM/EVENT_DAMAGE_AND_IMPACT_VIEWS.H"
extern void Events_RequestActorPosition(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle positionParamsBits);
extern void Events_ConsumeEventArgument(int unused0, int unused1, int unused2, int eventArgument);
extern void Events_PreserveEventArgument(int unused0, int unused1, int unused2, int eventArgument);
extern void Events_StartCameraFadeAtPoint(void *unused0, void *unused1, s32 unused2, CVector3 testPoint, ContactEffectStyle fadeParamsBits);

#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"
struct Shield;
void Events_ApplyDirectDamage(void *sourceArg, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyRadialDamage(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_ApplyRadialDamageWithKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
f32 Events_ComputeDamageScale(LevelActor *self, LevelActor *target, CVector3 position, f32 radius, s32 falloff, s32 flags, struct Shield **found);
void Events_RunFirstNodeOperation(void *actor, void *unusedTarget, s32 unusedKind, CVector3 input, ContactEffectStyle unusedParamsBits);
void Events_RunSecondNodeOperation(void *actor, void *unusedTarget, s32 unusedKind, CVector3 input, ContactEffectStyle unusedParamsBits);
#endif
