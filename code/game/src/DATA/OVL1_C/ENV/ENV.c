#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

#if !(defined(VERSION_US_REV1))
const float g_EnvWords1[2] = {
    1.5258789e-05f, 1.0f,
};
#endif

#if !(defined(VERSION_US_REV1))
const float g_EnvWords2[10] = {
    0.0f, 0.0f, 1.875f, 0.0f, 1.75f, 0.0f,
    1.75f, 0.0f, 0.0f, 0.0f,
};
#endif

#if defined(VERSION_US)
char s_EnvTGamText[8] =
    "_t\014m_Gam";
#endif

#if defined(VERSION_EU)
char k_EnvEncodedBytes[8] =
    "D\026\000\000\077333";
#endif

#if defined(VERSION_DE)
unsigned int k_EnvEncodedWords[2] = {
    0x38000000, 0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_EnvWords4_Env.c */
const float g_EnvWords4[2] = {
    1.5258789e-05f, 1.0f,
};

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_audioFrexpZero = 0000000000000000 = 0.0
   +0x08 g_audioFrexpUpperLimit = 3FF0000000000000 = 1.0
   +0x10 g_audioFrexpHalvingScale = 3FE0000000000000 = 0.5
   +0x18 g_audioFrexpLowerLimit = 3FE0000000000000 = 0.5
   +0x20 g_audioFrexpRestoreSignThreshold = 0000000000000000 = 0.0 */
const double g_EnvWords3[5] = {
    0.0,
    1.0,
    0.5,
    0.5,
    0.0,
};
#endif
