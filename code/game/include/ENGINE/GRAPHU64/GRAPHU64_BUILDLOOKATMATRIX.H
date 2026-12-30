#ifndef ENGINE_GRAPHU64_GRAPHU64_BUILDLOOKATMATRIX_H
#define ENGINE_GRAPHU64_GRAPHU64_BUILDLOOKATMATRIX_H
#include "TYPES.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/ITEMRECAT20V1.H"

f32 Graphu64_ApproachValue(f32 current, f32 target, f32 rate, f32 frameStep);
CVector3 *Graphu64_GetCachedSurfaceNormal(CVector3 *out, Node75 *node);
f32 Graphu64_ReduceAngle(f32 angle);
s32 Graphu64_UpdateCountdown(f32 *countdown);
#endif
