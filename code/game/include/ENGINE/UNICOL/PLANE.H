#ifndef ENGINE_UNICOL_PLANE_H
#define ENGINE_UNICOL_PLANE_H
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/PROBE.H"
#include "COMMON/VECTOR3.H"
#include "TYPES.H"
extern s32 Plane_TestPointNearPolygon(Polygon*polygon, CVector3*point, f32 radius);
extern void CPlane_ResetContact(ActorMotion *motion);
extern s32 CPlane_IsPointBehind(Probe *plane, CVector3 *testPoint);
#endif
