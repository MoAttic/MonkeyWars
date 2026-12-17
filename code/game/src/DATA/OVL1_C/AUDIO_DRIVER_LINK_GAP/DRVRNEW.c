#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

#if !(defined(VERSION_US_REV1))
const float g_alFxNewConstantWords_de_eu_eu_x_us[7] = {
    3.0e+01f, 0.0f, 5.7762263e-06f, 1.0f, 0.5625f, 0.0f,
    1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_effectDelayLengthUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x10 g_effectLowPassCoefficientScale = 3F10000000000000 = 6.103515625e-05 */
const struct {
    double d0[1];
    float w1[2];
    double d2[1];
} g_alFxNewConstantWords_us_rev1 = {
    { 4294967296.0 },
    { 5.7762263e-06f, 1.0f },
    { 6.103515625e-05 },
};

/* ROM-grounded data: src/k_alResampleNewConstantOne_us_rev1.c */
const float g_alResampleNewConstantWords[1] = {
    1.0f,
};
#endif
