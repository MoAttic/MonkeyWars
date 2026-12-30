#ifndef ANIM_CCOLLISION_TESTSEGMENTDISK_H
#define ANIM_CCOLLISION_TESTSEGMENTDISK_H
#include "COMMON/OUTPUT.H"
extern void CCollision_UpdateMaterialFlags(struct ActorMotion *motion, struct MotionContactResult *contact);
extern void CCollision_UpdateSurfaceResponseFlags(struct ActorMotion *motion, struct MotionContactResult *contact);

#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/VECTOR3.H"
void CCollision_ClearResultFlags(void);
s32 CCollision_IsNearerContact(ActorMotion *ray, BoxContactPolygon *polygon);
s32 CCollision_TestSegmentDisk(ActorMotion *ray, SurfaceHit *poly,CVector3 *point, f32 radius, s32 keep);
void CCollision_UpdateModelSurfaceFlags(ActorMotion *motion, u16 *surfaceKey);
#endif
