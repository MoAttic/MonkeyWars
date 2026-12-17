#ifndef SOUND_PLAYER_MOVEMENT_SCALAR_VIEW_H
#define SOUND_PLAYER_MOVEMENT_SCALAR_VIEW_H
#include "TYPES.H"
struct PlayerMovementScalarView {
    char pad0[0x20];
    f32 scalar;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SOUND_PLAYER_MOVEMENT_SCALAR_VIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SOUND_PLAYER_MOVEMENT_SCALAR_VIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
