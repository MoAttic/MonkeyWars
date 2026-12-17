#include "COMMON/OBJRECAT3CV2.H"
#include "TYPES.H"

/* 800CA60C_22.CPP */
#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_decimalInitialSign = 3FF0000000000000 = 1.0
   +0x08 k_decimalInitialFraction = 0000000000000000 = 0.0
   +0x10 k_decimalNegativeSign = BFF0000000000000 = -1.0
   +0x18 k_decimalInitialInteger = 0000000000000000 = 0.0
   +0x20 k_decimalIntegerRadix = 4024000000000000 = 10.0
   +0x28 k_decimalFractionZero = 0000000000000000 = 0.0
   +0x30 k_decimalFractionRadix = 4024000000000000 = 10.0
   +0x38 k_decimalInitialExponentSign = 3FF0000000000000 = 1.0
   +0x40 k_decimalNegativeExponentSign = BFF0000000000000 = -1.0
   +0x48 k_decimalInitialExponent = 0000000000000000 = 0.0
   +0x50 k_decimalExponentRadix = 4024000000000000 = 10.0
   +0x58 k_decimalDirectExponentLimit = 403E000000000000 = 30.0
   +0x60 k_decimalExponentLoopLimit = 0000000000000000 = 0.0
   +0x68 k_decimalInitialExponentScale = 3FF0000000000000 = 1.0
   +0x70 k_decimalExponentScaleRadix = 4024000000000000 = 10.0
   +0x78 k_decimalPowerRadix = 4024000000000000 = 10.0
   +0x80 k_decimalOverflowExponentLimit = 0000000000000000 = 0.0 */
const double k_xplusParsedecimaldoubleDataFloatConstantWords[17] = {
    1.0,
    0.0,
    -1.0,
    0.0,
    10.0,
    0.0,
    10.0,
    1.0,
    -1.0,
    0.0,
    10.0,
    30.0,
    0.0,
    1.0,
    10.0,
    10.0,
    0.0,
};
#endif

/* 8029FA7C_6.CPP */
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US)
const f32 k_xplusParsedecimaldoubleDataConstantWords[34] = {
    1.875f, 0.0f, 0.0f, 0.0f, -1.875f, 0.0f,
    0.0f, 0.0f, 2.5625f, 0.0f, 0.0f, 0.0f,
    2.5625f, 0.0f, 1.875f, 0.0f, -1.875f, 0.0f,
    0.0f, 0.0f, 2.5625f, 0.0f, 2.96875f, 0.0f,
    0.0f, 0.0f, 1.875f, 0.0f, 2.5625f, 0.0f,
    2.5625f, 0.0f, 0.0f, 0.0f,
};
#endif

/* 8029FA7C_7.CPP */

/* 8029FA7C_8.CPP */

/* 8029FA7C_9.CPP */

/* XPLUS_PARSEDECIMALDOUBLE_DATA_LINK_GAP_WORDS_US.CPP */
#if defined(VERSION_US)
unsigned int g_xplusParsedecimaldoubleDataLinkGapWords[2] = {
    0x18474144, 0x4745545F,
};
#endif
