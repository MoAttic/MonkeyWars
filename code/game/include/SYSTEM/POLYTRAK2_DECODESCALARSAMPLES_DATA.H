#include "PORT/PTR_OPS.H"
#line 1
#ifndef SYSTEM_POLYTRAK2_DECODESCALARSAMPLES_DATA_H
#define SYSTEM_POLYTRAK2_DECODESCALARSAMPLES_DATA_H
#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include <stddef.h>
#include "COMMON/SHAREDPLAYER.H"
struct LocalDecodeRange {
    uintptr_t unused;
    Polytrak2QuantizationRange range;
};
struct TrackBitarrayExpandCurveSamples {
    s32 keys;
    f32 baseValue;
    f32 valueRange;
    uintptr_t bitStreamAddress;
    f32 coeff[4];
    u32 segmentSampleCount;
    u32 segmentStartSample;
    s32 segmentIndex;
    s32 stride;
};
struct DecodeArray {
    uintptr_t base;
    Polytrak2QuantizationRange range;
    s32 count; /* 0x10 */
};
struct BitFieldSource {
    uintptr_t base;
    unsigned int width;
};
struct MotionPackHeader {
    s32 x;
    s32 pad4;
    s32 z;
    f32 f0C;
    s32 n10;
    s32 n14;
};
struct PolytrakWordAndTripleRecord {
    int wordValue;
    char pad0[0x4 - 0x0 - sizeof(int)];
    Triple tripleValue;
};
typedef struct RootActor { char pad0[0x100]; u32 flags; } RootActor;
typedef struct RootClip { u16 count,loopStart; char pad4[4]; f32 rate; } RootClip;
typedef struct AngleKeys { char header[8]; s16 keys[1]; } AngleKeys;
/* MotionPackHeader: six 4-byte words (x, pad4, z, f0C, n10, n14) = 24 bytes. */
_Static_assert(sizeof(struct MotionPackHeader) == 24, "motion pack record");
/* RootClip: u16 count + u16 loopStart + 4 pad bytes + f32 rate = 12 bytes. */
_Static_assert(sizeof(RootClip) == 12, "root clip record");
/* AngleKeys: 8 header bytes, then the s16 key run starting at offset 8; sizeof counts one key and rounds to 2. */
_Static_assert(sizeof(AngleKeys) == 10, "angle keys record");
_Static_assert(offsetof(AngleKeys, keys) == 8, "angle keys record");
struct PolytrakScalarSampleMetadata {
    f32 framePosition;
    char pad4[0x4];
    s16 frameCount;
    char padA[0x2];
    s32 loopStart;
    void *animationHandle;
#line 47
};
extern void Polytrak2_InitializeQuantizedArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange t, int elementCount);
extern int Polytrak2_GetPackedHighBitsSetElement(BitFieldSource *packedArray, int elementIndex);
extern f32 Polytrak2_GetQuantizedArrayElement(DecodeArray *packedArray, s32 elementIndex);
extern int Polytrak2_GetUnsignedArrayElement(BitFieldSource *packedArray, int elementIndex);
extern void Polytrak2_WriteQuantizedFloatAtAddress(uintptr_t bitAddress, Polytrak2QuantizationRange range, f32 sourceValue);
extern void Polytrak2_InitializeHighBitsSetArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange t, int elementCount);
extern void Polytrak2_StoreWordAndTriple(void *destination, int wordValue, Triple t);
extern f32 Polytrak2_ReadQuantizedFloatAtAddress(uintptr_t bitAddress, Polytrak2QuantizationRange range);
extern void Polytrak2_InitializeUnsignedArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange t, int elementCount);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
