#ifndef COMMON_LENS_FLARE_H
#define COMMON_LENS_FLARE_H
#include "TYPES.H"

/* Seven flare elements: radius, opacity, and RGB components. */
typedef struct FlareRadii { f32 value[7]; } FlareRadii;
typedef struct FlareAlphas { s32 value[7]; } FlareAlphas;
typedef struct FlareColors { s32 value[21]; } FlareColors;
extern const FlareRadii k_lensFlareRadii;
extern const FlareAlphas k_lensFlareAlphas;
extern const FlareColors k_lensFlareColors;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LENS_FLARE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LENS_FLARE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
