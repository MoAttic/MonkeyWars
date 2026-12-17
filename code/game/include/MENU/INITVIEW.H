#ifndef MENU_INITVIEW_H
#define MENU_INITVIEW_H
#include "TYPES.H"

typedef struct InitView { char pad0[4]; u32 flags; char pad8[0xF4]; f32 x, y, z; } InitView;

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_INITVIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_INITVIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
