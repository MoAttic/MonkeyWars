#ifndef ENGINE_EVENTS_EVENTS_PLAYTEAMCLIP_H
#define ENGINE_EVENTS_EVENTS_PLAYTEAMCLIP_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/BOX_CONTACT.H"

void Events_ApplyFlag400RadialKnockback(void *source, void *target, s32 kind, CVector3 position, ContactEffectStyle paramsBits);
void Events_FireWithinHeightRange(void *sourceActorArg, void *target, s32 kind, CVector3 eventPosition, ContactEffectStyle paramsBits);
void Events_PlayTeamClip(void *sourceActorArg, void *targetActorArg, s32 unusedEventKind, CVector3 soundPosition, ContactEffectStyle clipParamsBits);
void Events_SpawnFilteredActorEffect(void *actor, void *filterArg, s32 unusedEventKind, CVector3 position, ContactEffectStyle effectParamsBits);
void Events_StartActorEmitter(void *sourceActorArg, void *targetContextArg, s32 unused2, CVector3 emitterPosition, ContactEffectStyle emitterParamsBits);
#endif
