#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "AI/BARREL/CBARREL_TESTTARGETEYEOBSTRUCTION.H"






extern f32 Gobjinst_GetActorHeight(ActorInstanceHeader *actor);
extern s32 CCollision_SweepPoint(ActorInstanceHeader *actorStorage, CVector3 current, CVector3 desired, void *motionSettings);








s32 Cbarrel_TestTargetEyeObstruction(ActorInstanceHeader *attacker, void *unused, ActorInstanceHeader *target) {
    (void)unused;
    ActorInstanceHeader saved;
    CVector3 desired;
    s32 collisions;

    saved = *attacker;
    ((LevelActor *)(void *)attacker)->position0.y += Gobjinst_GetActorHeight(attacker);
    ((LevelActor *)(void *)attacker)->position0.y += ((LevelActor *)(void *)(target))->eyeHeight;

    desired = ((LevelActor *)(void *)(target))->position0;
    desired.y += Gobjinst_GetActorHeight(target);
    desired.y += ((LevelActor *)(void *)(target))->eyeHeight;

    collisions = CCollision_SweepPoint(attacker, ((LevelActor *)(void *)attacker)->position0, desired, &g_defaultProbeMotionSettings);
    if (((ActorInstanceHeader *)(g_currentActorInstance.actor)) == target)
        collisions = 0;

    *attacker = saved;
    return collisions;
}
