#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef OVLGAME_MENU_CONTROLLER_SELECTION_VIEW_H
#define OVLGAME_MENU_CONTROLLER_SELECTION_VIEW_H
#include "TYPES.H"
struct MenuControllerSelectionView {
    char pad0[0x20];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controllerProfile;
#else
#line 6
    s32 * controllerProfile;
#endif
#line 7
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_MENU_CONTROLLER_SELECTION_VIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_OVLGAME_MENU_CONTROLLER_SELECTION_VIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
