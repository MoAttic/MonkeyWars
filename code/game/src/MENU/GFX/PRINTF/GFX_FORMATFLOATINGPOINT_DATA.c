#include "TYPES.H"

/* 800E1118.CPP */
#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_formatNegativeThreshold = 0000000000000000 = 0.0
   +0x08 g_formatDefaultPrecisionScale = 412E848000000000 = 1000000.0
   +0x10 g_formatPositivePrecisionBase = 4024000000000000 = 10.0
   +0x18 g_formatZeroPrecisionScale = 3FF0000000000000 = 1.0
   +0x20 g_formatNegativePrecisionBase = 3FB999999999999A = 0.1
   +0x28 g_formatPrecisionPowerIdentity = 3FF0000000000000 = 1.0
   +0x30 g_formatRoundingNumerator = 3FE0000000000000 = 0.5
   +0x38 g_formatFixedZero = 0000000000000000 = 0.0
   +0x40 g_formatFixedMinimum = 3F1A36E2E0000000 = 9.999999747378752e-05
   +0x48 g_formatFractionCarryUnit = 3FF0000000000000 = 1.0
   +0x50 g_formatFractionDecimalBase = 4024000000000000 = 10.0
   +0x58 g_formatIntegerZero = 0000000000000000 = 0.0
   +0x60 g_formatDirectIntegerLimit = 41DFFFFFFFC00000 = 2147483647.0
   +0x68 g_formatLargeIntegerLimit = 3FE0000000000000 = 0.5
   +0x70 g_formatLargeIntegerReciprocalBase = 3FB999999999999A = 0.1
   +0x78 g_formatLargeIntegerRoundingBias = 3FA999999FFFFFFF = 0.05000000074505805
   +0x80 g_formatLargeIntegerDecimalBase = 4024000000000000 = 10.0
   +0x88 g_formatNormalizationDecimalBase = 4024000000000000 = 10.0
   +0x90 g_formatScientificReciprocalBase = 3FB99999A0000000 = 0.10000000149011612
   +0x98 g_formatScientificDigitLimit = 0000000000000000 = 0.0
   +0xA0 g_formatScientificRoundingBase = 3FF0000000000000 = 1.0
   +0xA8 g_formatScientificValueScale = 4024000000000000 = 10.0
   +0xB0 g_formatScientificPrecisionScale = 3FB999999999999A = 0.1
   +0xB8 g_formatScientificRoundingNumerator = 3FE0000000000000 = 0.5
   +0xC0 g_formatScientificFractionCarryUnit = 3FF0000000000000 = 1.0
   +0xC8 g_formatMantissaCarryLimit = 4024000000000000 = 10.0
   +0xD0 g_formatMantissaDecimalScale = 3FB999999999999A = 0.1
   +0xD8 g_formatScientificFractionDecimalBase = 4024000000000000 = 10.0 */
const double g_formatFloatingPointDoubleConstantsUsRev1[28] = {
    0.0,
    1000000.0,
    10.0,
    1.0,
    0.1,
    1.0,
    0.5,
    0.0,
    9.999999747378752e-05,
    1.0,
    10.0,
    0.0,
    2147483647.0,
    0.5,
    0.1,
    0.05000000074505805,
    10.0,
    10.0,
    0.10000000149011612,
    0.0,
    1.0,
    10.0,
    0.1,
    0.5,
    1.0,
    10.0,
    0.1,
    10.0,
};
#endif

/* 80414430.CPP */
#if defined(VERSION_US)
const u32 g_gfx_FormatFloatingPointConstantWords1[56] = {
    0x00000000, 0x00000000, 0x412E8480, 0x00000000, 0x40240000, 0x00000000,
    0x3FF00000, 0x00000000, 0x3FB99999, 0x9999999A, 0x3FF00000, 0x00000000,
    0x3FE00000, 0x00000000, 0x00000000, 0x00000000, 0x3F1A36E2, 0xE0000000,
    0x3FF00000, 0x00000000, 0x40240000, 0x00000000, 0x00000000, 0x00000000,
    0x41DFFFFF, 0xFFC00000, 0x3FE00000, 0x00000000, 0x3FB99999, 0x9999999A,
    0x3FA99999, 0x9FFFFFFF, 0x40240000, 0x00000000, 0x40240000, 0x00000000,
    0x3FB99999, 0xA0000000, 0x00000000, 0x00000000, 0x3FF00000, 0x00000000,
    0x40240000, 0x00000000, 0x3FB99999, 0x9999999A, 0x3FE00000, 0x00000000,
    0x3FF00000, 0x00000000, 0x40240000, 0x00000000, 0x3FB99999, 0x9999999A,
    0x40240000, 0x00000000,
};
#endif
