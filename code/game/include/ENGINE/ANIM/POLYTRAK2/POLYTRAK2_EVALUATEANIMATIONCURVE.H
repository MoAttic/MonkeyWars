#ifndef ENGINE_ANIM_POLYTRAK2_POLYTRAK2_EVALUATEANIMATIONCURVE_H
#define ENGINE_ANIM_POLYTRAK2_POLYTRAK2_EVALUATEANIMATIONCURVE_H
#include <stdint.h>
#include "TYPES.H"
#include "COMMON/STREAM.H"
#include "COMMON/ITEMRECAT20V1.H"

float Polytrak2_EvaluateAnimationCurve(Stream *stream, float time);
void Polytrak2_InitializePackedCurve(PackedCurveSegment *curve, uint64_t *stream);
void Polytrak2_WriteQuantizedFloatAndAdvance(uint64_t *stream, Polytrak2QuantizationRange range, f32 value);
#endif
