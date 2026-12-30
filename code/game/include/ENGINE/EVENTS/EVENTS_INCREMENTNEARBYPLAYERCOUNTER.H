#ifndef ENGINE_EVENTS_EVENTS_INCREMENTNEARBYPLAYERCOUNTER_H
#define ENGINE_EVENTS_EVENTS_INCREMENTNEARBYPLAYERCOUNTER_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/BOX_CONTACT.H"

void Events_DeactivateActor(u8 *object, s32 second, s32 third, struct IntPair pair);
void Events_SetActorLoopingSound(void *unused, void *objectArg, s32 third, CVector3 unusedPosition, ContactEffectStyle paramsBits);
void Events_StopActorLoopingSound(void *unused, u8 *object, s32 third, struct IntPair pair);
#endif
