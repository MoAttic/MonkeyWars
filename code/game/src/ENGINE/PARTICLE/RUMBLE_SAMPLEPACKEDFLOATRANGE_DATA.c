#include "include_asm.h"

/* ROM-grounded data: src/g_Rumble_SamplePackedFloatRangeConstantsUsRev1_RumbleSamplepackedfloatrangeData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_packedFloatRandomBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    float w1[1];
} g_Rumble_SamplePackedFloatRangeConstantsUsRev1 = {
    { 4294967296.0 },
    { 3.051851e-05f },
};
#pragma pack(pop)

#if defined(VERSION_US)
unsigned int k_RumbleSamplepackedfloatrangeEncodedWords[1] = {
    0x43414D45,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_RumbleSamplepackedfloatrangeEncodedWordsBlock2[1] = {
    0x20202020,
};
#endif

#if defined(VERSION_EU)
unsigned int k_RumbleSamplepackedfloatrangeEncodedWordsBlock1[1] = {
    0x00021043,
};
#endif

#if defined(VERSION_DE)
unsigned int k_RumbleSamplepackedfloatrangeOneWords[1] = {
    0x3F800000,
};
#endif
