#ifndef GAMECORE_CODE_H
#define GAMECORE_CODE_H
#include "TYPES.H"
struct VertexColorMeshView {
    u8 pad00[4];
    s32 count;
    u8 records[1];
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GAMECORE_CODE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GAMECORE_CODE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
