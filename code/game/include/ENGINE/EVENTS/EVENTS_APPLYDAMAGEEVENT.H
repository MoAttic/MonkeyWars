#ifndef ENGINE_EVENTS_EVENTS_APPLYDAMAGEEVENT_H
#define ENGINE_EVENTS_EVENTS_APPLYDAMAGEEVENT_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "COMMON/BOX_CONTACT.H"

struct SharedPlayer;

typedef struct PushStrength { u16 value; u16 pad; } PushStrength;

typedef struct PushScale { s8 value; } PushScale;

s32 Events_AdjustWeaponHitPosition(void *levelActor, CVector3 *hitPosition);
void Events_ApplyDamageEvent(LevelActor *source, LevelActor *target, s32 kind, CVector3 position, Shared_DamageParameters params, s32 falloff, s32 knockback, s32 flags);
s32 Events_CanAffectActor(char *actor, char *target);
s32 Events_CanDamageActor(LevelActor *source, LevelActor *target);
void Events_ComputeRadialImpulse(struct SharedPlayer *actor, u8 *other, PushStrength strength, PushScale scale, CVector3 *out);
void Events_PlayClipEvent(void *unusedSource, void *targetActorArg, s32 unusedEventKind, CVector3 soundPosition, ContactEffectStyle clipParamsBits);
void Events_PushFallen(void *damager, CVector3 position, ContactEffectStyle style);
void Events_SpawnActorEffect(void *actor, void *unused1, s32 unused2, CVector3 input, ContactEffectStyle paramsBits);
void Events_StopClipEvent(void *unused0, void *unused1, s32 unused2, CVector3 unusedPosition, ContactEffectStyle paramsBits);
void Events_UpdateNodeAtPosition(void *actor, CVector3 input, s32 enableNodeFlag);
#endif
