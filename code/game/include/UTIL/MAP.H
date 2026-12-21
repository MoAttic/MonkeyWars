#ifndef UTIL_MAP_H
#define UTIL_MAP_H
#include "TYPES.H"
struct MapBlockAllocatorView {
    char pad0[0x8];
    s32 remainingBlocks;
    char pad8[0xC - 0x8 - sizeof(s32)];
    s32 nextBlockAddress;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
