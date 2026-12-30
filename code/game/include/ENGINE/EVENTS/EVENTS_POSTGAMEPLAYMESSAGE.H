#ifndef ENGINE_EVENTS_EVENTS_POSTGAMEPLAYMESSAGE_H
#define ENGINE_EVENTS_EVENTS_POSTGAMEPLAYMESSAGE_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/BOX_CONTACT.H"

void Events_PostGameplayMessage(void *owner, void *actorArg, s32 event, CVector3 position, ContactEffectStyle paramsBits);
void Events_StartDisabledCameraEmitter(void *unused0, void *unused1, s32 unused2, CVector3 t, ContactEffectStyle vBits);
void Events_StartEnabledCameraEmitter(void *unused0, void *unused1, s32 unused2, CVector3 t, ContactEffectStyle vBits);
#endif
