#ifndef ENGINE_UNICOL_COLLIDE_CCOLLISION_INTERSECTSEGMENTBOX_H
#define ENGINE_UNICOL_COLLIDE_CCOLLISION_INTERSECTSEGMENTBOX_H
#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"

s32 CCollision_ApplyMotionResponse(ActorMotion *a);
s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);
s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *t);
#endif
