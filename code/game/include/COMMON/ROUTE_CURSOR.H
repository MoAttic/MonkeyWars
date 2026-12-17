#ifndef COMMON_ROUTE_CURSOR_H
#define COMMON_ROUTE_CURSOR_H
#include "TYPES.H"
struct RouteCursorState {
    s8 state;
    s8 clip;
    s16 frame;
    s16 previous;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ROUTE_CURSOR_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ROUTE_CURSOR_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
