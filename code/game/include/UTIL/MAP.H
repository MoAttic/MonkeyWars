#ifndef UTIL_MAP_H
#define UTIL_MAP_H
#include "TYPES.H"
struct MapBlockAllocatorView {
    char pad0[0x8];
    s32 remainingBlocks;
    char pad8[0xC - 0x8 - sizeof(s32)];
    s32 nextBlockAddress;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_UTIL_MAP_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_UTIL_MAP_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
