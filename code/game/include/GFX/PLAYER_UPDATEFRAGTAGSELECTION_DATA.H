#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#define GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H
#include "TYPES.H"
#include "COMMON/MTX.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct Player1680 {
    char pad0[0x5DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mount;
#else
#line 9
    PlayerEyePositionView *mount;
#endif
#line 10
    char pad5E0[0x1640 - 0x5E0];
    Mtx views[1];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GFX_PLAYER_UPDATEFRAGTAGSELECTION_DATA_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
