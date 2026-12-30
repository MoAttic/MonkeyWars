#ifndef ENGINE_UNICOL_PLANE_H
#define ENGINE_UNICOL_PLANE_H
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PROBE.H"
#include "COMMON/VECTOR3.H"
#include "TYPES.H"
extern s32 Plane_TestPointNearPolygon(SurfaceHit *polygon, CVector3 *point, f32 radius);
extern void CPlane_ResetContact(ActorMotion *motion);

void CPlane_BuildTriangleNormal(SurfaceHit *object);
void Plane_BuildBoxFace0(SurfaceHit *quad, CVector3 *points);
void Plane_BuildBoxFace1(SurfaceHit *quad, CVector3 *points);
void Plane_BuildBoxFace2(SurfaceHit *quad, CVector3 *points);
void Plane_BuildBoxFace3(SurfaceHit *quad, CVector3 *points);
void Plane_BuildBoxFace4(SurfaceHit *quad, CVector3 *points);
void Plane_BuildBoxFace5(SurfaceHit *quad, CVector3 *points);
#endif
