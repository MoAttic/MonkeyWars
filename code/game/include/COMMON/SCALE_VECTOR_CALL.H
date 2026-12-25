#ifndef COMMON_SCALE_VECTOR_CALL_H
#define COMMON_SCALE_VECTOR_CALL_H
#include "TYPES.H"

/* On its own, because other units and COMMON/APPROACHLOCATION.H still declare this function with other types. */
extern void Graphu64_ScaleVector(void *scaledVector, void *inputVector, f32 scaleFactor);
#endif
