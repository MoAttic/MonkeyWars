#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_RESET_STORAGE_H
#define MENU_RESET_STORAGE_H
#include "TYPES.H"
typedef struct {
    u8 padding_0[4];
    f32 closeDelay;
    u8 padding_8[884];
    s32 selectedIndex;
} ResetTimerStorage;
typedef struct {
    u8 padding_0[1688];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 12
    void * controller;
#endif
#line 13
} ResetOwnerStorage;
typedef struct {
    u8 padding_0[176];
    s32 buttons;
} ResetFlagsStorage;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_RESET_STORAGE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_RESET_STORAGE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
