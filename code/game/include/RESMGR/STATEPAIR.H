#ifndef RESMGR_STATEPAIR_H
#define RESMGR_STATEPAIR_H
#include "TYPES.H"
struct StatePair {
    f32 value;
    s32 state;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RESMGR_STATEPAIR_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RESMGR_STATEPAIR_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
