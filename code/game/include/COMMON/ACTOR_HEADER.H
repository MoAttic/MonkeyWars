#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ACTOR_HEADER_H
#define COMMON_ACTOR_HEADER_H
#include "TYPES.H"
/* Common actor header occupies player offsets 0 through 0x1B. */
struct ModelBlend;
struct EffectOwnerObject {
    char pad[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 8
    struct ModelBlend *owner;
#endif
#line 9
    u8 reserved1C[0x740 - 0x1C];
    u8 effect740;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTOR_HEADER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTOR_HEADER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
