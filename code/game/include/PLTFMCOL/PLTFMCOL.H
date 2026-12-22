#ifndef PLTFMCOL_PLTFMCOL_H
#define PLTFMCOL_PLTFMCOL_H
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ANIM/RAY180.H"
extern void CPlatformCollision_BuildWorldBounds(char *obj, CVector3 *corners, char *floor, s32 attachment);
extern void CPlatformCollision_PushActorFromBox(ActorMotion *actor, PlatformCollisionEntryOwner *owner, RayCornerBounds *bounds, SurfaceHit *query, CollisionProbe *input);
extern void CPlatformCollision_PushActorFromCylinder(ActorMotion *actor, PlatformCollisionEntryOwner *owner, RayCornerBounds *bounds, SurfaceHit *query, CollisionProbe *input);
extern void CPlatformCollision_TraceShape(ActorMotion *actor, PlatformCollisionEntryOwner *owner);
extern void CPlatformCollision_ProcessRiderMotion(ActorMotion *actor, SourceBarrelUpdateActorController *input);
extern void CPlatformCollision_LiftActorToSurface(ActorMotion *actor, void *owner, InputCPlatformCollisionLiftActorToSurface *input, SurfaceHit *query);
#endif
