#ifndef WEAPONS_MEASUREDRECAT1D8V3_H
#define WEAPONS_MEASUREDRECAT1D8V3_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 0x1D8; storage view, complete object unknown. */

/* Measured 1-byte access at 0x34; storage view, complete object unknown. */
struct WeaponModeByteView { unsigned char padding[52]; s8 value; };
/* Measured 4-byte access at 0x128; storage view, complete object unknown. */
struct WeaponOriginScalarView { unsigned char padding[296]; f32 value; };
/* Measured 4-byte access at 0x698; storage view, complete object unknown. */

/* Measured 4-byte access at 0x168; storage view, complete object unknown. */

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
