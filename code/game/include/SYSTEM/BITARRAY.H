#ifndef SYSTEM_BITARRAY_H
#define SYSTEM_BITARRAY_H
#include "COMMON/LOCALDECODERANGE.H"
extern unsigned int Bitarray_GetWordBitOffset(unsigned int value);
extern u32 Bitarray_GetRequiredBitCount(s32 value);

#include "TYPES.H"
#include "COMMON/STREAM.H"
s32 Bitarray_ExpandMotionPack(void *sourceMotionPack, void *destinationMotionPack);
s32 Bitarray_GetQuantizationBitCount(f32 quantizationError);
void Bitarray_SeekCurveSegment(Stream *compressedCurve, u32 sampleIndex);
#endif
