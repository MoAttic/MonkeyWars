#ifndef ENGINE_UNICOL_POLYCOL_POLYCOL_TRACEGEOMETRY_H
#define ENGINE_UNICOL_POLYCOL_POLYCOL_TRACEGEOMETRY_H
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern CVector3 g_collisionTraceViewUpVector;

#include "TYPES.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/LEVEL_ACTOR.H"
s32 CPolyCollision_TraceBoxFaces(ActorMotion *ray, void *unusedPlatform, void *corners, s32 *quad);
s32 CPolyCollision_TraceCylinderFaces(ActorMotion *ray, LevelActor *platform, void *corners, s32 *contactPolygon);
void CPolyCollision_TraceWorldElements(ActorMotion *ray);
#endif
