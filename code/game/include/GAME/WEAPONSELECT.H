#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef GAME_WEAPONSELECT_H
#define GAME_WEAPONSELECT_H
#include "TYPES.H"
#include "COMMON/S2.H"
struct WeaponSelectBrain {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 6
    SharedPlayer *player;
#endif
#line 7
    char pad4[0x2E0];
    s32 switchTimer;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GAME_WEAPONSELECT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GAME_WEAPONSELECT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
