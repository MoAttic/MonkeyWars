#include "include_asm.h"

/* ROM-grounded data: src/k_gskyGetmeanviewdistanceDataFloatConstantWordsUsRev1.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_screenMessageScaleDivisorStep = 41F0000000000000 = 4294967296.0 */
const double k_gskyGetmeanviewdistanceDataFloatConstantWords[1] = {
    4294967296.0,
};
