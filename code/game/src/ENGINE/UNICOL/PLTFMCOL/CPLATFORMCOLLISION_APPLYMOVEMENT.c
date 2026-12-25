#include "ANIM/RAY180.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "ANIM/CPLATFORMCOLLISION_APPLYMOVEMENT.H"

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

/** Set flag 8 in the first object and flag 0x10 in the second. */
void CPlatformCollision_MarkBlocked(void *first, void *second) {
    ActorMotion *actor = first;
    LevelActor *input = second;
    actor->flags |= 8u;
    input->motionState = (s32)((u32)input->motionState | 0x10u);
}

void CPlatformCollision_ApplyMovement(void *platformMotion, void *levelActor) {
    ActorMotion *actor = platformMotion;
    LevelActor *target = levelActor;
    CVector3 *position = &target->position1;
    actor->flags |= 8u;
    Graphu64_AddVec3(position, position, &actor->velocity);
}
