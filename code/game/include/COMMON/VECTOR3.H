#ifndef COMMON_VECTOR3_H
#define COMMON_VECTOR3_H
#include "TYPES.H"

struct CVector3_t;
typedef struct CVector3_t CVector3;

struct CVector3_t;
struct CVector3_t {
    f32 x;
    f32 y;
    f32 z;
};

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_VECTOR3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_VECTOR3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
