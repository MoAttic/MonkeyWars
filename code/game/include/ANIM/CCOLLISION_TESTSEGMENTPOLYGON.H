#ifndef ANIM_CCOLLISION_TESTSEGMENTPOLYGON_H
#define ANIM_CCOLLISION_TESTSEGMENTPOLYGON_H
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/OUTPUT.H"
extern void CCollision_ClearContactNormal(ActorMotion *motion);
extern s32 CCollision_HasMatchingNormal(ActorMotion *motion, PolygonCCollisionTestSegmentPolygon *polygon);
extern void CCollision_CopyPolygonNormal(ActorMotion *motion, const Polygon *polygon);
#endif
