#ifndef ENGINE_GRAPHU64_GRAPHU64_MATRIXFROMEULERXYZ_H
#define ENGINE_GRAPHU64_GRAPHU64_MATRIXFROMEULERXYZ_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"

void Graphu64_BuildAxisAngleMatrix(f32 (*mfThis)[4], f32 Theta, f32 X, f32 Y, f32 Z);
void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);
f32 Graphu64_GetPointDistance(f32 *a, f32 *b);
f32 Graphu64_GetSquaredDistance(f32 *a, f32 *b);
void Graphu64_IdentityMatrix(void *matrixStorage);
s32 Graphu64_LimitVectorLength(f32 *vectorComponents, f32 maximumLength);
void Graphu64_MatrixFromEulerXYZ(f32 *m, f32 x, f32 y, f32 z);
void Graphu64_ProjectPoint(void *matrix, void *inputPoint, CVector3 *localDirection);
void Graphu64_TransformDirection(void *matrix, void *inputDirection, void *transformedDirection);
void Graphu64_TransformDirectionTranspose(void *matrix, void *inputDirection, void *outputDirection);
void Graphu64_TransformPoints(f32 *m, f32 *in, f32 *out, u32 count);
#endif
