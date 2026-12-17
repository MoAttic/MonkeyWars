#include "include_asm.h"

/* 800C9270.CPP */
#if !(defined(VERSION_US_REV1))
const unsigned int g_packedArrayUnsignedBias_StorageWords[2] = {
    0x41F00000, 0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock1_Polytrak2ReadquantizedstreamvalueData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_packedArrayUnsignedBias = 41F0000000000000 = 4294967296.0 */
const double k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock1[1] = {
    4294967296.0,
};
#endif

/* 800C9278.CPP */
#if !(defined(VERSION_US_REV1))
const unsigned int g_packedRangeUnsignedBias_StorageWords[2] = {
    0x41F00000, 0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_Polytrak2ReadquantizedstreamvalueEncodedWords_Polytrak2ReadquantizedstreamvalueData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_packedRangeUnsignedBias = 41F0000000000000 = 4294967296.0 */
const double k_Polytrak2ReadquantizedstreamvalueEncodedWords[1] = {
    4294967296.0,
};
#endif

/* 800C9280.CPP */
#if !(defined(VERSION_US_REV1))
const unsigned int g_packedStreamUnsignedBias_StorageWords[2] = {
    0x41F00000, 0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock2_Polytrak2ReadquantizedstreamvalueData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_packedStreamUnsignedBias = 41F0000000000000 = 4294967296.0 */
const double k_Polytrak2ReadquantizedstreamvalueEncodedWordsBlock2[1] = {
    4294967296.0,
};
#endif
