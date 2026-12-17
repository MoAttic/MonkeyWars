#ifndef COMMON_MEASUREDRECAT14V2_H
#define COMMON_MEASUREDRECAT14V2_H
#include "COMMON/MEASURED_STORAGE.H"
/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* Measured 4-byte access at 0x18; storage view, complete object unknown. */
struct WorldTrackedRecordView { unsigned char padding[24]; s32 value; };
/* Measured 4-byte access at 0xC; storage view, complete object unknown. */

/* Measured 4-byte access at 0x10; storage view, complete object unknown. */

/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASUREDRECAT14V2_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASUREDRECAT14V2_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
