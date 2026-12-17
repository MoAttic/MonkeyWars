#ifndef ANIM_MEASUREDRECAT8V3_H
#define ANIM_MEASUREDRECAT8V3_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 8; storage view, complete object unknown. */

/* Measured 4-byte access at 0x48; storage view, complete object unknown. */

/* Measured 4-byte access at 0x4C; storage view, complete object unknown. */
struct Measured { unsigned char padding[76]; f32 value; };
/* Measured 4-byte access at 0x50; storage view, complete object unknown. */

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ANIM_MEASUREDRECAT8V3_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ANIM_MEASUREDRECAT8V3_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
