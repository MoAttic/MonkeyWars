#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_LEVELSELECT_TYPES_H
#define MENU_LEVELSELECT_TYPES_H
#include "TYPES.H"

typedef struct LevelSelectDescriptor {
    u8 reservedPrefix[0x2D8];
    u32 flags;
} LevelSelectDescriptor;

typedef struct LevelSelectOwner {
    u32 reservedPrefix[3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr descriptor;
#else
#line 12
    LevelSelectDescriptor *descriptor;
#endif
#line 13
} LevelSelectOwner;

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_LEVELSELECT_TYPES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_LEVELSELECT_TYPES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
