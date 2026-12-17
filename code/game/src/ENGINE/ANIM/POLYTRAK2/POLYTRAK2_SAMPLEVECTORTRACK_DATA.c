#include "TYPES.H"

/* 800C9130.CPP */
#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_rotationTrackFirstSpanTestBias = 41F0000000000000 = 4294967296.0
   +0x08 g_rotationTrackFirstSpanIndexBias = 41F0000000000000 = 4294967296.0
   +0x10 g_rotationTrackFirstWrappedIntegerSpanBias = 41F0000000000000 = 4294967296.0
   +0x18 g_rotationTrackFirstWrappedValueSpanBias = 41F0000000000000 = 4294967296.0
   +0x20 g_rotationTrackFirstWrappedSpanBias = 41F0000000000000 = 4294967296.0
   +0x28 g_rotationTrackSecondSpanTestBias = 41F0000000000000 = 4294967296.0
   +0x30 g_rotationTrackSecondSpanIndexBias = 41F0000000000000 = 4294967296.0
   +0x38 g_rotationTrackSecondWrappedIntegerSpanBias = 41F0000000000000 = 4294967296.0
   +0x40 g_rotationTrackSecondWrappedValueSpanBias = 41F0000000000000 = 4294967296.0
   +0x48 g_rotationTrackSecondWrappedSpanBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[10];
    float w1[1];
} k_Polytrak2SamplevectortrackEncodedWords = {
    {
        4294967296.0, 4294967296.0, 4294967296.0, 4294967296.0,
        4294967296.0, 4294967296.0, 4294967296.0, 4294967296.0,
        4294967296.0, 4294967296.0,
    },
    { 1.0f },
};
#pragma pack(pop)
#endif

/* 8025E5B0_10.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US)
const f32 g_rotationTrackFirstSpanTestBias_StorageWords_Polytrak2SamplevectortrackData[21] = {
    30.0f, 0.0f, 30.0f, 0.0f, 30.0f, 0.0f,
    30.0f, 0.0f, 30.0f, 0.0f, 30.0f, 0.0f,
    30.0f, 0.0f, 30.0f, 0.0f, 30.0f, 0.0f,
    30.0f, 0.0f, 1.0f,
};
#endif

/* 8025E5B0_12.CPP */

/* 8025E5B0_13.CPP */
