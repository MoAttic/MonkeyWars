#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "WEAPONS/BARREL_UPDATETRACKGOALS.H"

extern void Cbarrel_ResolveTrackGoal(void *, void *, void *);
extern void Barrel_FillAnchorTargetInfo(void *, void *, void *);

/* The goal of an actor with nothing to track: kind 3 at its own position. */
static inline void clear_goal(CTargetInfo *out, CVector3 position) {
    CVector3 zero = {0.0f, 0.0f, 0.0f};

    out->kind = 3;
    out->target = NULL;
    out->m_DeltaAngle = 0.0f;
    out->m_vTargetPos = position;
    out->m_vDeltaTargetPos = zero;
    out->m_DistFrom = 0.0f;
    position.y = 0.0f;
    out->m_vXZTargetPos = position;
    out->m_vXZDeltaTargetPos = zero;
    out->m_XZDistFrom = 0.0f;
}

void Barrel_UpdateTrackGoals(LevelActor *actor, Dest *tracker, CTargetInfo *targetInfos, s32 updateTrackedTarget, s32 updateAnchorTarget) {
    f32 lockTimeLeft;
    f32 targetTimer;

    targetTimer = tracker->targetTimer;
    if (targetTimer > 0.0f) {
        lockTimeLeft = targetTimer - g_frameElapsedTime;
        tracker->targetTimer = lockTimeLeft;
        if (lockTimeLeft <= 0.0f) {
            ((tracker->lockedTarget) = (void *)(0));
#line 28
            tracker->targetTimer = 0.0f;
        }
    }
    if (updateTrackedTarget != 0) {
        Cbarrel_ResolveTrackGoal(actor, tracker, &targetInfos[1]);
#line 33
    } else {
        clear_goal(&targetInfos[1], actor->position0);
    }
    if (updateAnchorTarget != 0) {
        Barrel_FillAnchorTargetInfo(actor, tracker, targetInfos);
#line 53
        return;
    }
    clear_goal(&targetInfos[0], actor->position0);
}
