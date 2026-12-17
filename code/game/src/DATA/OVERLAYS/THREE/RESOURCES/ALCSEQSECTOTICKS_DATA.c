#include "include_asm.h"

/* ROM-grounded data: src/ALCSEQSECTOTICKS_ENCODED_WORDS_US_REV1.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_compressedSecondsToTicksTempoUnsignedBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    unsigned int w1[1];
} k_AlcseqsectoticksEncodedWords = {
    { 4294967296.0 },
    { 0x4F000000 },
};
#pragma pack(pop)

#if defined(VERSION_US)
unsigned int k_AlcseqsectoticksEncodedWordsBlock1[3] = {
    0x40010000, 0x00000C43, 0x4672616D,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_AlcseqsectoticksEncodedWordsBlock3[3] = {
    0x002791AC, 0x002791EC, 0x002790F0,
};
#endif

#if defined(VERSION_EU)
unsigned int k_AlcseqsectoticksEncodedWordsBlock2[3] = {
    0x00229ED8, 0x00229EE0, 0x00229EE8,
};
#endif

#if defined(VERSION_DE)
char s_AlcseqsectoticksAudioCsplayText[12] =
    "audio/csplay";
#endif
