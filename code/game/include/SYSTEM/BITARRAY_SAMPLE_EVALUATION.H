#ifndef SYSTEM_BITARRAY_SAMPLE_EVALUATION_H
#define SYSTEM_BITARRAY_SAMPLE_EVALUATION_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/LOCALDECODERANGE.H"
extern uint64_t Bitarray_GetCurveBitAddress(char *object);
extern void Bitarray_ReadStridedFloatSamples(uint64_t *stream, float *samples, int count);
#endif
