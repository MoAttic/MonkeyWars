#include "include_asm.h"

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_sampleTrackUnsignedConversionBias = 41F0000000000000 = 4294967296.0
   +0x08 g_trackSectionUnsignedConversionBias = 41F0000000000000 = 4294967296.0 */
const double g_sampleTrackUnsignedConversionBias_StorageWords[2] = {
    4294967296.0,
    4294967296.0,
};
