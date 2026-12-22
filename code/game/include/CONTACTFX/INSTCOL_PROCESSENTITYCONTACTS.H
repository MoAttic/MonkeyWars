#ifndef CONTACTFX_INSTCOL_PROCESSENTITYCONTACTS_H
#define CONTACTFX_INSTCOL_PROCESSENTITYCONTACTS_H
#include "COMMON/BOX_CONTACT.H"
extern s32 CInstanceCollision_TestBoxFaces(ActorMotion *ray, BoxContactActor *actor, CVector3 *origin, CVector3 *vertices, BoxContactTransform *transform, s32 index);
extern void CInstanceCollision_TraceActorBounds(ActorMotion *ray, BoxContactActor *actor, CVector3 *origin);
#endif
