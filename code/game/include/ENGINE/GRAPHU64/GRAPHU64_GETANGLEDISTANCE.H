#ifndef ENGINE_GRAPHU64_GRAPHU64_GETANGLEDISTANCE_H
#define ENGINE_GRAPHU64_GRAPHU64_GETANGLEDISTANCE_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

void Graphu64_InterpolateVector(CVector3 *result, f32 t, void *a, void *b);
void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
void Graphu64_NormalizeVec3(f32 *vectorComponents);
void Graphu64_ScaleVector(void *scaledVector, void *inputVector, f32 scaleFactor);
void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);
#endif
