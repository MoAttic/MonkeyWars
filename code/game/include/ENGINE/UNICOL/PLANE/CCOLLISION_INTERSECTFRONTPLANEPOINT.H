#ifndef ENGINE_UNICOL_PLANE_CCOLLISION_INTERSECTFRONTPLANEPOINT_H
#define ENGINE_UNICOL_PLANE_CCOLLISION_INTERSECTFRONTPLANEPOINT_H
#include "TYPES.H"
#include "COMMON/OUTPUT.H"

f32 CCollision_GetSurfaceHeight(SurfaceHit *query, f32 x, f32 z);
s32 CCollision_IntersectFrontPlaneFraction(SurfaceHit *poly,void *start, void *segmentEnd, f32 *outputFraction);
s32 CCollision_IsPointInsideDisk(void *poly, void *point, f32 radius, void *testPoint);
s32 CCollision_IsPointInsidePolygon(SurfaceHit *poly, void *testPoint);
#endif
