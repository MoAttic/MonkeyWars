#include "PORT/GUEST_LAYOUT.H"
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
    u8 reserved[3];
} __attribute__((aligned(4))) Shared_DamageParameters;
struct EventCallbackEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr callback;
#else
#line 13
    EventsDispatchCallbackCallback callback;
#endif
#line 14
    s32 unused;
};
struct ClipEventTargetView {
    u8 type;
    u8 pad1[0x17];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr kind;
#else
#line 19
    s32 *kind;
#endif
#line 20
    u8 pad1C[0xB4];
    s32 value;
};
extern void Events_DispatchCallback(void *actor, void *source, s32 event, CVector3 position, struct ResourceManagerState state);
extern void Events_ForwardCallback(void *sourceActor, void *targetActor, s32 eventKind, CVector3 eventPosition, ResourceManagerState eventParams);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_EVENTS_APPLYDAMAGEEVENT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_EVENTS_APPLYDAMAGEEVENT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
