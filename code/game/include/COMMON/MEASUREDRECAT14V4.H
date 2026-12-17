#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MEASUREDRECAT14V4_H
#define COMMON_MEASUREDRECAT14V4_H
#include "COMMON/MEASURED_STORAGE.H"
#include "COMMON/MEASUREDRECAT14V2.H"
/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* Measured 4-byte access at 0x18; storage view, complete object unknown. */
/* Measured 4-byte access at 0xC; storage view, complete object unknown. */

/* Measured 4-byte access at 0x10; storage view, complete object unknown. */

/* Measured 4-byte access at 0x14; storage view, complete object unknown. */

/* Measured 4-byte access at 0x14; storage view, complete object unknown. */
#if __SIZEOF_POINTER__ > 4
struct SceneLevelNameView { unsigned char padding[20]; N64cGuestPtr value; };
#else
#line 15
struct SceneLevelNameView { unsigned char padding[20]; void * * * value; };
#endif
#line 16
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASUREDRECAT14V4_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MEASUREDRECAT14V4_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
