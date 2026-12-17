#ifndef SYSTEM_VISDATA_H
#define SYSTEM_VISDATA_H
#include "TYPES.H"
struct Frustum {
    f32 planes[6][4];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_VISDATA_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SYSTEM_VISDATA_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
