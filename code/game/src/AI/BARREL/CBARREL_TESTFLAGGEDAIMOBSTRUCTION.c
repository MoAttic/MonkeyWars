#include "PORT/STORAGE_VIEW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

typedef struct CollisionInfo CollisionInfo;

extern unsigned char g_particleCollisionProbeResult[];
#define g_particleCollisionProbeResult STORAGE_VIEW(g_particleCollisionProbeResult, CollisionInfo)
extern f32 Gobjinst_GetActorHeight(ActorInstanceHeader *);
extern s32 CCollision_SweepPoint(ActorInstanceHeader *actorStorage, CVector3 current, CVector3 desired, CollisionInfo *motionSettings);

s32 Cbarrel_TestFlaggedAimObstruction(ActorInstanceHeader *probingActor, void *unused, ActorInstanceHeader *target) {
    ActorInstanceHeader saved;
    CVector3 desired;
    f32 scale;

    saved = *probingActor;
    scale = g_barrelFlaggedAimProbeScale;
    ((DraftAimPlayer *)probingActor)->position.y += Gobjinst_GetActorHeight(probingActor) * scale;
    ((DraftAimPlayer *)probingActor)->position.y += ((DraftAimPlayer *)probingActor)->height;

    desired = ((ActorBarrelIsTargetInViewCone *)(target))->position;
    desired.y += Gobjinst_GetActorHeight(target) * scale;
    desired.y += ((ActorBarrelIsTargetInViewCone *)(target))->eye;

    CCollision_SweepPoint(probingActor, ((Player *)(probingActor))->pos, desired, &g_particleCollisionProbeResult);
    *probingActor = saved;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_collisionProbeActorOne, StateFlags *) != 0 && (GUEST_GET(g_collisionProbeActorOne, StateFlags *)->flags & 2)) {
#else
#line 32
    if (g_collisionProbeActorOne != 0 && (g_collisionProbeActorOne->flags & 2)) {
#endif
        return 1;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_collisionProbeActorTwo, StateFlags *) != 0 && (GUEST_GET(g_collisionProbeActorTwo, StateFlags *)->flags & 2)) {
#else
#line 35
    if (g_collisionProbeActorTwo != 0 && (g_collisionProbeActorTwo->flags & 2)) {
#endif
        return 1;
    }
    return 0;
}
