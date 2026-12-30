#ifndef ENGINE_UNICOL_COLLIDE_CCOLLISION_TESTRAYCYLINDER_H
#define ENGINE_UNICOL_COLLIDE_CCOLLISION_TESTRAYCYLINDER_H
#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/OUTPUT.H"

void CCollision_SetUniformSweepExtent(ActorMotion *motion, float extent);
void CCollision_StoreContactResult(ActorMotion *contactInput);
s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top, f32 bottom, s32 clip, SurfaceHit *poly, s32 keep);
#endif
