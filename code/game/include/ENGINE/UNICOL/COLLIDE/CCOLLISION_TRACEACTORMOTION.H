#ifndef ENGINE_UNICOL_COLLIDE_CCOLLISION_TRACEACTORMOTION_H
#define ENGINE_UNICOL_COLLIDE_CCOLLISION_TRACEACTORMOTION_H
#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"

void CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
#endif
