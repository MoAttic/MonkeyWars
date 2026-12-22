#ifndef SYSTEM_BITARRAY_SAMPLE_EVALUATION_H
#define SYSTEM_BITARRAY_SAMPLE_EVALUATION_H
#include "COMMON/LOCALDECODERANGE.H"
extern f32 Bitarray_EvaluateCubicPolynomial(s32 constantBits, s32 linearBits, s32 quadraticBits, s32 cubicBits, s32 unused4, f32 sampleTime);
extern uintptr_t Bitarray_GetCurveBitAddress(char *object);
extern void Bitarray_ReadStridedFloatSamples(uintptr_t *bitCursor, void *sampleRecords, s32 sampleCount);
#endif
