#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"

typedef struct CollisionInfo CollisionInfo;

extern f32 Gobjinst_GetActorHeight(ActorInstanceHeader *);
extern s32 CCollision_SweepPoint(ActorInstanceHeader *actorStorage, CVector3 current, CVector3 desired, CollisionInfo *motionSettings);

s32 Cbarrel_TestFlaggedAimObstruction(ActorInstanceHeader *probingActor, void *unused, ActorInstanceHeader *target) {
    ActorInstanceHeader saved;
    CVector3 desired;
    f32 scale;

    saved = *probingActor;
    scale = g_barrelFlaggedAimProbeScale;
    ((LevelActor *)probingActor)->position0.y += Gobjinst_GetActorHeight(probingActor) * scale;
    ((LevelActor *)probingActor)->position0.y += ((LevelActor *)probingActor)->eyeHeight;

    desired = ((LevelActor *)(target))->position0;
    desired.y += Gobjinst_GetActorHeight(target) * scale;
    desired.y += ((LevelActor *)(target))->eyeHeight;

    CCollision_SweepPoint(probingActor, ((LevelActor *)(probingActor))->position0, desired, &g_particleCollisionProbeResult);
    *probingActor = saved;

    if (((StateFlags *)(g_collisionProbeActorOne)) != 0 && (((StateFlags *)(g_collisionProbeActorOne))->flags & 2)) {
        return 1;
    }
    if (((StateFlags *)(g_collisionProbeActorTwo)) != 0 && (((StateFlags *)(g_collisionProbeActorTwo))->flags & 2)) {
        return 1;
    }
    return 0;
}
