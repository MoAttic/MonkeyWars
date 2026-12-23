#include "PORT/PTR_OPS.H"
#line 1
#ifndef SYSTEM_EVENTS_APPLYDAMAGEEVENT_H
#define SYSTEM_EVENTS_APPLYDAMAGEEVENT_H
#include "COMMON/TARGET.H"
/* Damage packet passed by value to the area-hit callbacks: the s_CEventValue of the damage effects (2-4, 15-20,
 * 25), typed so at load (manifest AnimationEventDamage, CEventValueDamage) and built so by the port's own senders. */
typedef struct Shared_DamageParameters {
    u16 radius;
    u16 damage;
    s8 impulse;
} __attribute__((aligned(4))) Shared_DamageParameters;
_Static_assert(sizeof(Shared_DamageParameters) == 8, "a damage packet is two words");
struct EventCallbackEntry {
    void *callback;
#line 14
    s32 unused;
};
extern void Events_DispatchCallback(void *actor, void *source, s32 event, CVector3 position, struct ResourceManagerState state);
extern void Events_ForwardCallback(void *sourceActor, void *targetActor, s32 eventKind, CVector3 eventPosition, ResourceManagerState eventParams);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
