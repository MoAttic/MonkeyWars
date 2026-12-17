#ifndef WEAPONS_MEASUREDRECAT1D8V2_H
#define WEAPONS_MEASUREDRECAT1D8V2_H
#include "COMMON/MEASURED_STORAGE.H"
#include "WEAPONS/MEASUREDRECAT1D8V3.H"
/* Measured 4-byte access at 0x1D8; storage view, complete object unknown. */

/* Measured 4-byte access at 0x124; storage view, complete object unknown. */
struct WeaponChargeAccumulatorView { unsigned char padding[292]; f32 value; };
/* Measured 4-byte access at 0x128; storage view, complete object unknown. */
/* Measured 4-byte access at 0x698; storage view, complete object unknown. */

/* Measured 4-byte access at 0x168; storage view, complete object unknown. */

/* Measured 1-byte access at 0xCB; storage view, complete object unknown. */
struct WeaponFireLatchView { unsigned char padding[203]; s8 value; };
/* Measured 4-byte access at 0x13C; storage view, complete object unknown. */

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WEAPONS_MEASUREDRECAT1D8V2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
