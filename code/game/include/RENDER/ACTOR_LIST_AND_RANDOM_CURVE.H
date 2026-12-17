#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_ACTOR_LIST_AND_RANDOM_CURVE_H
#define RENDER_ACTOR_LIST_AND_RANDOM_CURVE_H
#include "TYPES.H"
struct ActorList {
    s32 pad0;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actors;
#else
#line 6
    struct SnapshotActorView *actors;
#endif
#line 7
    s32 count;
};
/* Type 1 curves choose a new random value each period. */
typedef struct RandomCurve {
    s32 type;
    f32 period;
    u8 minimum;
    u8 maximum;
} RandomCurve;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_ACTOR_LIST_AND_RANDOM_CURVE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_ACTOR_LIST_AND_RANDOM_CURVE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
