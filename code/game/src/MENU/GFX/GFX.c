#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/SITYPE.H"
#include "sys/sys_thread.h"

/* 804143B0.CPP */
#if !(defined(VERSION_EU_X) || defined(VERSION_US_REV1))
/* Seconds of the monotonic clock, from an arbitrary start. */
f64 Gfx_GetNormalizedCounter(void) {
    return (f64)Sys_ThreadClock() / 1.0e9;
}
#endif
#if defined(VERSION_US)
unsigned int k_GfxEncodedWordsBlock1[1] = {
    0x5F47524F,
};
#endif

/* 804143B0_2.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Seconds of the monotonic clock, from an arbitrary start. */
f64 Gfx_GetConvertedCounterRatio(void) {
    return (f64)Sys_ThreadClock() / 1.0e9;
}
#endif
