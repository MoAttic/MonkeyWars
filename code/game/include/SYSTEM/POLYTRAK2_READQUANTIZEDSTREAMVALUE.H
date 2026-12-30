#ifndef SYSTEM_POLYTRAK2_READQUANTIZEDSTREAMVALUE_H
#define SYSTEM_POLYTRAK2_READQUANTIZEDSTREAMVALUE_H
#include "COMMON/LOCALDECODERANGE.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
extern f32 Polytrak2_ReadQuantizedStreamValue(LocalDecodeRange *valueStream);
extern unsigned int Polytrak2_ReadCursorBits(uint64_t *bitCursor, unsigned int bitCount);
extern void Polytrak2_SeekArrayElement(BitFieldSource *record, int index);
extern void Polytrak2_SkipCursorBits(uint64_t *bitCursor, int bitCount);

#include "TYPES.H"
f32 Polytrak2_SampleAnimationCurve(TrackBitarrayExpandCurveSamples *track, f32 time, s32 unusedFirst, s32 unusedSecond);
#endif
