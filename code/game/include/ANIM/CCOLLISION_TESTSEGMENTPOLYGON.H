#ifndef ANIM_CCOLLISION_TESTSEGMENTPOLYGON_H
#define ANIM_CCOLLISION_TESTSEGMENTPOLYGON_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/OUTPUT.H"
extern void CCollision_ClearContactNormal(ActorMotion *motion);

#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
void CCollision_ProjectSegmentOntoSurface(ActorMotion *segment, SurfaceHit *query);
void CCollision_ResetContactNormal(ActorMotion *motion);
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, SurfaceHit *poly, s32 keep);
#endif
