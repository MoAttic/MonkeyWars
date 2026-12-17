#ifndef COMMON_MODEL_INSTANCE_H
#define COMMON_MODEL_INSTANCE_H
#include "TYPES.H"
struct ObjectSceneChangeInstanceModel {
    char pad0[4];
    s16 index;
    char pad6[0xDE];
    u16 id;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MODEL_INSTANCE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MODEL_INSTANCE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
