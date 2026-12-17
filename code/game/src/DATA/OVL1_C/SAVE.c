#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

#if !(defined(VERSION_US_REV1))
const float k_saveFloatConstantWords[9] = {
    3.0e+01f, 0.0f, 5.7762263e-06f, 32768.0f, 3.0517578e-05f, 1.0f,
    2.0f, 4.0f, 1.0f,
};
#endif

#if defined(VERSION_DE)
char s_SaveAudioSaveCText[12] =
    "audio/save.c";
#endif

#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_reverbDelayFloatConversionBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    float w1[1];
} k_saveFloatConstantWordsBlock1 = {
    { 4294967296.0 },
    { 5.7762263e-06f },
};
#pragma pack(pop)

/* ROM-grounded data: src/k_saveFloatConstantWordsBlock2_Save.c */
const float k_saveFloatConstantWordsBlock2[3] = {
    32768.0f, 3.0517578e-05f, 1.0f,
};

/* ROM-grounded data: src/k_saveFloatConstantWordsBlock3_Save.c */
const float k_saveFloatConstantWordsBlock3[3] = {
    2.0f, 4.0f, 1.0f,
};
#endif
