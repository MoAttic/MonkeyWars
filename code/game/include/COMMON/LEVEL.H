#ifndef COMMON_LEVEL_H
#define COMMON_LEVEL_H
#include "TYPES.H"
struct ItemOvlSceneDispatchSelectedEntityKinds;
typedef struct ItemOvlSceneDispatchSelectedEntityKinds ItemOvlSceneDispatchSelectedEntityKinds;



struct ItemOvlSceneDispatchSelectedEntityKinds;
struct ItemOvlSceneDispatchSelectedEntityKinds {
    char pad0[0x11];
    u8 kind;
    char pad12[2];
};

struct Level;

struct Level;
typedef struct Level Level;

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LEVEL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
