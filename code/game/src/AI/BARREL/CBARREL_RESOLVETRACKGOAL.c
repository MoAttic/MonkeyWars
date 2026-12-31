#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/MATH_HELPERS.H"
#include "WEAPONS/CBARREL_RESOLVETRACKGOAL.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "BARREL_CLASSIFYTARGET.H"

extern s32 Cbarrel_UpdateTrackerAim(LevelActor *actor, struct Dest *tracker, LevelActor *target);
extern LevelActor *Cbarrel_SelectCombatTarget(LevelActor *actor, struct Dest *tracker, s32 lineOfSight, s32 combat);
extern f32 Barrel_FindClearAimAngle(LevelActor *actor, CVector3 pos, LevelActor *target, f32 distance);
extern f32 Barrel_GetSignedAngleToPoint(LevelActor *actor, CVector3 pos);
struct Cursor;
extern Location *Playerai_GetRouteCursorPoint(struct Cursor *slot);
extern f32 Gobjinst_GetActorRadius(LevelActor *actor);
extern f32 InstHdr_GetActorReach(LevelActor *object);
/* The definition takes the position as a struct Triple of three integer words, in general registers. */
extern void InstHdr_CopyActorPositionAndModel(LevelActor *levelActor, struct Triple pos, CVector3 *outPos, void **outRoom, s32 unused6, s32 unused7);
#define InstHdr_CopyActorPositionAndModel(a, pos, c, d, e, f) \
    InstHdr_CopyActorPositionAndModel(a, *(struct Triple *)&(pos), c, d, e, f)
#line 20
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_SubtractVectors(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_ScaleVector(CVector3 *result, CVector3 *vec, f32 scale);


/* Places the goal beside kind-7 targets: pushed away from the anchor by both extents. */
static inline void Weapons_PlaceGoalBeside(LevelActor *actor, LevelActor *target, LevelActor *anchor, CVector3 *outPos, void **outRoom) {
    CVector3 dir;
    CVector3 goal;
    if (anchor != 0) {
        Graphu64_SubtractVectors(&dir, &target->position0, &anchor->position0);
        dir.y = 0.0f;
        Graphu64_NormalizeVec3(&dir.x);
    } else {
        dir.x = 0.0f;
        dir.y = 0.0f;
        dir.z = 0.0f;
    }
    Graphu64_ScaleVector(&dir, &dir, Gobjinst_GetActorRadius(target) + Gobjinst_GetActorRadius(actor) + g_goalBesideActorClearance);
    Graphu64_AddVec3(&goal, &target->position0, &dir);
    InstHdr_CopyActorPositionAndModel(target, goal, outPos, outRoom, 0, 0);
}

static void Cbarrel_RefreshTrackedTarget(LevelActor *actor, struct Dest *tracker) {
    if (((u32)tracker->flags & 0x40000U) != 0U && tracker->lockedTarget == NULL) {
        if (Cbarrel_UpdateTrackerAim(actor, tracker, ((LevelActor *)(tracker->combatTarget))) == 0) {
            tracker->flags = ((u32)tracker->flags & ~0x40000U);
        }
    } else {
        tracker->combatTarget = Cbarrel_SelectCombatTarget(actor, tracker, 0, 1);
    }
}

/* The goal at a target, and how far short of it the actor stops. */
static f32 Cbarrel_GoalAtTarget(LevelActor *actor, const struct Dest *tracker, LevelActor *target, s32 kind,
                                CVector3 *pos, void **room) {
    if (kind == 7) {
        Weapons_PlaceGoalBeside(actor, target, ((LevelActor *)(tracker->anchorTarget)), pos, room);
    } else {
        *pos = target->position0;
        *room = target->model;
    }
    const f32 gap = Gobjinst_GetActorRadius(target) + Gobjinst_GetActorRadius(actor);
    if (kind == 2) {
        return gap + k_barrelKindTwoApproachPadding;
    }
    return kind == 5 || kind == 7 ? 0.0f : gap;
}

/* The goal with nothing to aim at: a route point, the home point or the actor. Returns whether the aim searches for a
 * clear line to it. */
static bool Cbarrel_GoalWithoutTarget(LevelActor *actor, struct Dest *tracker, s32 kind, CVector3 *pos, void **room,
                                      f32 *gap) {
    *gap = Gobjinst_GetActorRadius(actor);
    switch (kind) {
    case 4: {
        const Location *loc = Playerai_GetRouteCursorPoint((struct Cursor *)&tracker->routeCursor);
        *pos = loc->pos;
        *gap = 0.0f;
        *room = loc->room;
        return tracker->routeCursor.state == 2 || tracker->routeCursor.state == kind;
    }
    case 3:
        *pos = tracker->positionB0;
        *room = tracker->surfaceBC;
        return true;
    default:
        *pos = actor->position0;
        *room = actor->model;
        return false;
    }
}

/** Picks what the tracker aims at (its target, itself, a slot or home point, or the actor) and
    fills out with the kind, target, reach, goal position and its offset from the actor, both in 3D
    and flattened to the ground plane. */
void Cbarrel_ResolveTrackGoal(LevelActor *actor, struct Dest *tracker, CTargetInfo *out) {
    CVector3 pos;
    CVector3 probe;
    CVector3 away;
    CVector3 delta;
    void *room;
    f32 range;
    f32 gap;
    bool boost = true;

    if (tracker->kind1Slot == g_world.kind1Cursor) {
        Cbarrel_RefreshTrackedTarget(actor, tracker);
    }
    LevelActor *target = ((LevelActor *)(tracker->combatTarget));
    const s32 kind = Barrel_ClassifyTarget(actor, tracker, target);
    if (target != 0) {
        gap = Cbarrel_GoalAtTarget(actor, tracker, target, kind, &pos, &room);
    } else {
        boost = Cbarrel_GoalWithoutTarget(actor, tracker, kind, &pos, &room, &gap);
    }
    Graphu64_AddVec3(&pos, &pos, &tracker->goalOffset);
    if (gap > 0.0f) {
        Graphu64_SubtractVectors(&away, &actor->position0, &pos);
        const f32 angle = Graphu64_GetHorizontalAngle(&away);
        pos.x -= gap * sinf(angle);
        pos.z -= gap * cosf(angle);
    }
    if (boost) {
        const f32 reach = InstHdr_GetActorReach(actor);
        probe.x = actor->position0.x + reach * sinf(tracker->height8C);
        probe.y = tracker->height90;
        probe.z = actor->position0.z + reach * cosf(tracker->height8C);
        range = Barrel_FindClearAimAngle(actor, probe, target, k_barrelClearAimSearchRange);
        pos.y = tracker->height90;
    } else {
        range = Barrel_GetSignedAngleToPoint(actor, pos);
    }
    Graphu64_SubtractVectors(&delta, &pos, &actor->position0);
    out->kind = kind;
    ((out->target) = (target));
    out->m_DeltaAngle = range;
    out->m_vTargetPos = pos;
    out->m_vDeltaTargetPos = delta;
    out->m_DistFrom = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
    delta.y = 0.0f;
    pos.y = 0.0f;
    out->m_vXZTargetPos = pos;
    out->m_vXZDeltaTargetPos = delta;
    out->m_XZDistFrom = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
}
