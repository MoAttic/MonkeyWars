#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"
#if defined(VERSION_US)
const unsigned int k_dispatchControllerButtonEventJumpTableTrailingWords[3] = { 0x00400000, 0x00020004, 0x00000004 };
#endif
#if defined(VERSION_EU)
const unsigned int k_dispatchControllerButtonEventJumpTableTrailingWords[3] = { 0x00C81804, 0x00A91006, 0x00624025 };
#endif

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_xmathScaleExponentOverflow = 7FF0000000000000 = inf
   +0x08 k_xmathScaleExponentUnit = 3FF0000000000000 = 1.0
   +0x10 k_xmathScaleExponentDenormalUnit = 3FF0000000000000 = 1.0 */
const double k_xMathConstantWords[3] = {
    __builtin_inf(),
    1.0,
    1.0,
};
