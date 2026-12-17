#ifndef FRONTEND_MENUTRANSITIONSIGNAL_H
#define FRONTEND_MENUTRANSITIONSIGNAL_H
#include "TYPES.H"

typedef struct { s32 selection; s32 trigger; } MenuTransitionSignal;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_MENUTRANSITIONSIGNAL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_MENUTRANSITIONSIGNAL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
