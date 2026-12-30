#ifndef ENGINE_GRAPHU64_GRAPHU64_PACKFIXEDMATRIX_H
#define ENGINE_GRAPHU64_GRAPHU64_PACKFIXEDMATRIX_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/LEVEL_ACTOR.H"

void GraphU64_PackFixedMatrix(f32 *src, PackedMatrixWords *dst);
CVector3 Graphu64_BlendRandomDirection(CVector3 *in, f32 amount);
CVector3 Graphu64_BlendRandomXDirection(CVector3 *in, f32 amount);
CVector3 Graphu64_BlendRandomYDirection(CVector3 *in, f32 amount);
void Graphu64_ConvertMatrixToFixed(f32 *src, PackedMatrixWords *dst);
void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right);
void Graphu64_UnpackFixedMatrix(f32 *dst, PackedMatrixWords *src);
#include "COMMON/OBJRECAT4V7.H"
CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *input);
void Graphu64_ComputeViewMatrix(MatrixF *mtx, CVector3 *eye, CVector3 *target, CVector3 *up);
void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
void Graphu64_MultiplyMatrices(f32 *out, f32 *left, f32 *right);
void Graphu64_TransformBoundingBox(f32 m[4][4], ModelBoundingBox *box, ModelBoundingBox *out);
#endif
