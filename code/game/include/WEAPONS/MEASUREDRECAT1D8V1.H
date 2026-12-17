#ifndef WEAPONS_MEASUREDRECAT1D8V1_H
#define WEAPONS_MEASUREDRECAT1D8V1_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 0x1D8; storage view, complete object unknown. */

/* Measured 4-byte access at 0x6AC; storage view, complete object unknown. */
struct WeaponAlternateFireFlagsView { unsigned char padding[1708]; s32 value; };
/* Measured 2-byte access at 0x62E; storage view, complete object unknown. */

/* Measured 4-byte access at 0x13C; storage view, complete object unknown. */

/* Measured 4-byte access at 0x40; storage view, complete object unknown. */
struct WeaponReleasedFireLevelView { unsigned char padding[64]; f32 value; };
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
