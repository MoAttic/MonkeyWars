#ifndef COMMON_GFX_H
#define COMMON_GFX_H
#include "TYPES.H"

typedef union Gfx {
    struct { u32 w0; u32 w1; } words;
    u64 force_structure_alignment;
} Gfx;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_GFX_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_GFX_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
