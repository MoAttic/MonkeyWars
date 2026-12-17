#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_CTEAMSELECT_DRAWTEAMICONS_H
#define MENU_CTEAMSELECT_DRAWTEAMICONS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct WeaponMenuPlayer {
    char pad[0x5DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr view;
#else
#line 7
    WeaponMenuView *view;
#endif
#line 8
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_CTEAMSELECT_DRAWTEAMICONS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_CTEAMSELECT_DRAWTEAMICONS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
