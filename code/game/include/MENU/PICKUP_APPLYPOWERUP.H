#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_PICKUP_APPLYPOWERUP_H
#define MENU_PICKUP_APPLYPOWERUP_H
#include "TYPES.H"
/* Timed pickup family: common effect payload followed by a word amount. */
typedef struct TimedItemEffect {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 6
    void *resource;
#endif
#line 7
    s16 id;
    s16 sound;
    s16 callback;
    s16 reservedA;
    s32 amount;
} TimedItemEffect;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_PICKUP_APPLYPOWERUP_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_PICKUP_APPLYPOWERUP_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
