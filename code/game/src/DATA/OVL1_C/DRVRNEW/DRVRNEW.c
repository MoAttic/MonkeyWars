#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

/* ROM-grounded us-rev1 data; explicit withholding in other holders. */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_lowPassCoefficientScale = 3F10000000000000 = 6.103515625e-05 */
const double g_DrvrnewWords1[1] = {
    6.103515625e-05,
};

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_US)
const unsigned int k_DrvrnewEncodedWords[2] = {
    0x40D00000, 0x00000000,
};
#endif

#if defined(VERSION_US)
unsigned int k_DrvrnewEncodedWordsBlock1[2] = {
    0xC86D0200, 0x08000C00,
};
#endif

#if defined(VERSION_EU)
float k_DrvrnewEncodedWordsBlock2[2] = {
    1.0f, 1.7904929f,
};
#endif

#if defined(VERSION_DE)
char k_DrvrnewEncodedBytes[8] =
    "o/env.c\000";
#endif
