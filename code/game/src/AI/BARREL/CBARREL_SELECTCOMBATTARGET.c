#include <math.h>
#include "include_asm.h"
#include "PORT/GAME_FAIL.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "TYPES.H"
#include "COMMON/APPROACHLOCATION.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "GAME/CCOLLISION_COPYPOSITIONANDGETMODELFLAGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "AI/BARREL/CBARREL_SELECTCOMBATTARGET.H"
#include "BARREL_CLASSIFYTARGET.H"

/* Tests target visibility against range and horizontal and vertical angles. */





extern f32 Gobjinst_GetActorHeight(LevelActor *);
extern CQuatern Gobjinst_BuildActorAimQuaternion(LevelActor *);
extern void MatrixFromQuaternion(f32 *, f32 *);

s32 Cbarrel_IsTargetInViewCone(LevelActor *viewer, LevelActor *target, f32 range, f32 across, f32 up)
{
  CVector3 from;
  CVector3 to;
  CVector3 dir;
  CVector3 ahead;
  CVector3 forward;
  CVector3 flatDir;
  CVector3 flatForward;
  CVector3 pitchDir;
  CVector3 pitchForward;
  CQuatern rotation;
  Matrix matrix;
  f32 distance;
  f32 dirLength;
  f32 forwardLength;
  f32 angle;
  f32 dot;
  from = viewer->position0;
  from.y += viewer->eyeHeight;
  from.y += Gobjinst_GetActorHeight(viewer) * 0.9f;
  to = target->position0;
  to.y += target->eyeHeight;
  to.y += Gobjinst_GetActorHeight(target) * 0.9f;
  Graphu64_SubtractVectors(&dir, &to, &from);
  distance = sqrtf(((dir.x * dir.x) + (dir.y * dir.y)) + (dir.z * dir.z));
  /* A distance that is not a number is out of every range. */
  if (!(distance <= range))
  {
    return 0;
  }
  rotation = Gobjinst_BuildActorAimQuaternion(viewer);
  MatrixFromQuaternion(&rotation.x, (f32 *)&matrix);
  ahead.x = 0.0f;
  ahead.y = 0.0f;
  ahead.z = distance;
  Graphu64_TransformPoint(&matrix, &ahead, &forward);
  across *= 0.5f;
  up *= 0.5f;
  flatDir.x = dir.x;
  flatDir.y = 0.0f;
  flatDir.z = dir.z;
  dirLength = sqrtf((flatDir.x * flatDir.x) + (flatDir.z * flatDir.z));
  if (dirLength != 0.0f)
  {
    flatDir.x /= dirLength;
    flatDir.z /= dirLength;
  }
  flatForward.x = forward.x;
  flatForward.y = 0.0f;
  flatForward.z = forward.z;
  forwardLength = sqrtf((flatForward.x * flatForward.x) + (flatForward.z * flatForward.z));
  if (forwardLength != 0.0f)
  {
    flatForward.x /= forwardLength;
    flatForward.z /= forwardLength;
  }
  dot = ((flatDir.x * flatForward.x) + (flatDir.y * flatForward.y)) + (flatDir.z * flatForward.z);
  /* The arc cosine reads a table and has no entry for a value that is not finite. */
  if (!isfinite(dot))
  {
    return 0;
  }
  angle = Graphu64_ArcCos(dot);
  if (angle < 0.0f)
  {
    angle = -angle;
  }
  if (across < angle)
  {
    return 0;
  }
  pitchDir.x = 0.0f;
  pitchDir.z = dirLength;
  pitchDir.y = dir.y;
  Graphu64_NormalizeVec3(&pitchDir.x);
  pitchForward.x = 0.0f;
  pitchForward.z = forwardLength;
  pitchForward.y = forward.y;
  Graphu64_NormalizeVec3(&pitchForward.x);
  dot = ((pitchDir.x * pitchForward.x) + (pitchDir.y * pitchForward.y)) + (pitchDir.z * pitchForward.z);
  if (!isfinite(dot))
  {
    return 0;
  }
  angle = Graphu64_ArcCos(dot);
  if (up < ((angle < 0.0f) ? (-angle) : (angle)))
  {
    return 0;
  }
  return 1;
}

/* A kind that aims at its candidate has one. The other kinds aim at places of the tracker. */
static const LevelActor *Cbarrel_NeedCandidate(const LevelActor *candidate, s32 kind) {
    if (candidate == NULL) {
        G_Fatal("aim kind %d has no candidate", kind);
    }
    return candidate;
}

/* The point and room that the aim at a candidate of this kind starts from. */
static void Cbarrel_GetAimPoint(LevelActor *actor, Dest *tracker, LevelActor *candidate, s32 kind, CVector3 *pos,
                                void **room) {
    switch (kind) {
    case 6:
        *pos = actor->position0;
        *room = actor->model;
        return;
    case 4: {
        const ApproachLocation *location = Playerai_GetRouteCursorPoint((struct Cursor *)&tracker->routeCursor);
        *pos = location->pos;
        *room = location->room;
        return;
    }
    case 3:
        *pos = tracker->positionB0;
        *room = tracker->surfaceBC;
        return;
    case 7:
        approach(actor, candidate, tracker->anchorTarget, pos, room);
        return;
    case 1: {
        const s32 resolvedRoom = CCollision_CopyPositionAndGetModelFlags(actor, Cbarrel_NeedCandidate(candidate, kind)->position0,
                                                                  candidate->model, pos);
        *room = (void *)(intptr_t)resolvedRoom;
        if (resolvedRoom != 0) {
            return;
        }
        break;
    }
    default:
        break;
    }
    *pos = Cbarrel_NeedCandidate(candidate, kind)->position0;
    *room = candidate->model;
}

s32 Cbarrel_UpdateTrackerAim(LevelActor *actor, Dest *tracker, LevelActor *candidate) {
    CVector3 pos,hit;
    void *room;
    const s32 targetKind = Barrel_ClassifyTarget(actor, tracker, candidate);

    Cbarrel_GetAimPoint(actor, tracker, candidate, targetKind, &pos, &room);
    if (CCollision_CopyProbePosition(actor, pos, room, &hit) != 0) {
#line 173
        if (Region_IsPointInTriangleXZ((struct Node75 *)actor->model, hit.x, hit.z) != 0) {
#line 174
            tracker->height90 = hit.y;
        } else {
            tracker->height90 = (f32) (hit.y + k_barrelTargetAimOffsets[0]);
        }
        Graphu64_SubtractVectors(&hit, &hit, &actor->position0);
        tracker->height8C = (f32) (Graphu64_GetHorizontalAngle(&hit) + k_barrelTargetAimOffsets[1]);
        return 1;
    }
    if (targetKind == 1) {
        tracker->height90 = pos.y;
        tracker->height8C = (f32) (actor->yaw + Barrel_GetSignedAngleToPoint(actor, pos));
        return 1;
    }
    return 0;
}

extern f32 g_barrelInitialBestTargetDistance;
extern s32 Cinema_IsSequenceInWindow(void);
extern s32 Cinema_GetSequenceRequest(void);
extern LevelActor *Playerai_FindNearestLivePlayer(void *players, CVector3 point, void *exclude);
extern LevelActor *Playerai_FindNearestPlayer(void *players, CVector3 point);
extern f32 Barrel_GetEyeDistanceSquared(void *candidate, CVector3 point);
extern f32 Barrel_GetFlatDistanceSquared(void *candidate, CVector3 point);
extern s32 Insthdr_HasActorTerritory(void *actor);
extern f32 InstHdr_GetActorTerritoryRadius(void *actor);
extern s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *info);

/* A running sequence lets actors search only while it asks for it. */
static bool Cbarrel_SequenceAllowsSearch(void) {
    if (Cinema_IsSequenceInWindow() == 0) {
        return true;
    }
    if (Cinema_GetSequenceRequest() < 10) {
        return false;
    }
    return Cinema_GetSequenceRequest() < 61;
}

/* The nearest player around the actor that is in play, or null. */
static LevelActor *Cbarrel_FindPlayerCandidate(LevelActor *actor) {
    LevelActor *candidate;

    if (((u32)actor->flags & 0x300000U) != 0U) {
        candidate = Playerai_FindNearestLivePlayer(&g_gameSession.menu[0], actor->position0, ((void *)(actor->behavior.animation)));
    } else {
        candidate = Playerai_FindNearestPlayer(&g_gameSession.menu[0], actor->position0);
    }
    if (candidate != 0 && ((SharedPlayer *)candidate)->runType != 0 && ((SharedPlayer *)candidate)->actionState != 1) {
        return candidate;
    }
    return 0;
}

/* Whether combat allows the actor to take on a candidate: it can move, the candidate is in its territory and the aim
 * reaches it. */
static bool Cbarrel_MayEngage(LevelActor *actor, Dest *tracker, LevelActor *candidate) {
    if (((s32 *)(actor->definition))[0] == 1 && tracker->motionPhase == 0) {
        return false;
    }
    if (Insthdr_HasActorTerritory(actor) != 0) {
        const f32 reach = Barrel_GetFlatDistanceSquared(candidate, tracker->positionB0);
        const f32 range = InstHdr_GetActorTerritoryRadius(actor);
        if (range * InstHdr_GetActorTerritoryRadius(actor) <= reach) {
            return false;
        }
    }
    return Cbarrel_UpdateTrackerAim(actor, tracker, candidate) != 0;
}

static bool Cbarrel_IsViewBlocked(LevelActor *actor, LevelActor *candidate) {
    const ActorInstanceHeader saved = *(ActorInstanceHeader *)actor;
    actor->position0.y += Gobjinst_GetActorHeight(actor);
    actor->position0.y += candidate->eyeHeight;
    CVector3 target = candidate->position0;
    target.y += Gobjinst_GetActorHeight(candidate);
    target.y += candidate->eyeHeight;
    s32 blocked = CCollision_SweepPoint(actor, actor->position0, target, &g_defaultProbeMotionSettings);
    if (((ActorInstanceHeader *)(g_currentActorInstance.actor)) == (ActorInstanceHeader *)candidate) {
        blocked = 0;
    }
    *(ActorInstanceHeader *)actor = saved;
    return blocked != 0;
}

/* The nearest of the tracker's own entry and the player around the actor that passes the tests asked for. */
static LevelActor *Cbarrel_FindBestCandidate(LevelActor *actor, Dest *tracker, s32 lineOfSight, s32 combat) {
    LevelActor *candidates[2];
    LevelActor *best = 0;
    f32 bestDistance;
    s32 count = 0;

    if (combat != 0 && tracker->animation != 0) {
        candidates[count++] = ((LevelActor *)(tracker->animation));
    }
    if (((u32)((s32 *)(actor->definition))[1] & 0x400U) == 0U) {
        LevelActor *player = Cbarrel_FindPlayerCandidate(actor);
        if (player != 0) {
            candidates[count++] = player;
        }
    }
    bestDistance = g_barrelInitialBestTargetDistance;
    for (s32 i = 0; i < count; i++) {
        LevelActor *candidate = candidates[i];
        const f32 distance = Barrel_GetEyeDistanceSquared(candidate, actor->position0);
        if (!(distance < bestDistance)) {
            continue;
        }
        if (combat != 0 && !Cbarrel_MayEngage(actor, tracker, candidate)) {
            continue;
        }
        if (lineOfSight != 0 && Cbarrel_IsViewBlocked(actor, candidate)) {
            continue;
        }
        bestDistance = distance;
        best = candidate;
    }
    return best;
}

/* Picks the best target for an actor: the tracker's locked target (0x78) if it has one, otherwise
 * gathers up to two candidates (the tracker's own entry at 0x68 and the nearest player found around the
 * actor), keeps the nearest within g_barrelInitialBestTargetDistance that passes the territory/visibility tests
 * (Cbarrel_UpdateTrackerAim_CbarrelSelectcombattarget and a line-of-sight probe through CCollision_SweepPoint when requested), and remembers the
 * actor's position as the tracker's home when nothing qualified. */
LevelActor *Cbarrel_SelectCombatTarget(LevelActor *actor, Dest *tracker, s32 lineOfSight,
                                                   s32 combat) {
    LevelActor *best = 0;

    if (tracker->lockedTarget != NULL) {
        if (combat != 0) {
            Cbarrel_UpdateTrackerAim(actor, tracker, tracker->lockedTarget);
        }
        return ((LevelActor *)(tracker->lockedTarget));
    }
    if (Cbarrel_SequenceAllowsSearch()) {
        best = Cbarrel_FindBestCandidate(actor, tracker, lineOfSight, combat);
    }
    if (combat != 0 && best == 0 &&
        Cbarrel_UpdateTrackerAim(actor, tracker, 0) == 0) {
        tracker->positionB0 = actor->position0;
        tracker->surfaceBC = ((LevelActor *)(actor))->model;
    }
    return best;
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
