#include "include_asm.h"

/* ROM-grounded data: src/g_videoScaleUnsignedBias_StorageWords_VideoScaleUnsignedBiasData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_videoScaleUnsignedBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    unsigned int w1[1];
} g_videoScaleUnsignedBias_StorageWords = {
    { 4294967296.0 },
    { 0x4F000000 },
};
#pragma pack(pop)

#if defined(VERSION_US)
unsigned int k_VideoScaleUnsignedBiasEncodedWords[1] = {
    0x000F534D,
};
#endif

#if defined(VERSION_EU)
unsigned int k_VideoScaleUnsignedBiasThirtyWords[1] = {
    0x41F00000,
};
#endif

#if defined(VERSION_DE)
unsigned int k_VideoScaleUnsignedBiasEncodedWordsBlock1[1] = {
    0x72656164,
};
#endif
