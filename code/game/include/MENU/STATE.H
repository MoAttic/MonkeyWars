#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_STATE_H
#define MENU_STATE_H
#include "TYPES.H"

struct StateMenuConfirmGermanExtraOptions;
struct StateMenuConfirmGermanExtraOptions {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 7
    void *first;
#endif
#line 8
    char pad4[0x34 - 4];
    s32 ready;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_STATE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_STATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
