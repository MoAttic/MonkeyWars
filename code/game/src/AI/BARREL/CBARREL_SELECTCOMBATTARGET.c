#include <math.h>
#include "include_asm.h"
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
  MatrixFromQuaternion(&rotation, &matrix);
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
  Graphu64_NormalizeVec3(&pitchDir);
  pitchForward.x = 0.0f;
  pitchForward.z = forwardLength;
  pitchForward.y = forward.y;
  Graphu64_NormalizeVec3(&pitchForward);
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

s32 Cbarrel_UpdateTrackerAim(TrackerAimActorView *actor, Dest *tracker, TrackerAimActorView *candidate) {
    CVector3 pos,hit;
    void *room;
    f32 unusedAimValue;
    TrackerAimActorView *unusedAimActor;
    s32 resolvedRoom;
    s32 targetKind;
    s32 unusedAimState;
    ApproachLocation *approachLocation;
    Runtime *runtime;

    if (tracker->health == 0) {
        targetKind = 6;
    } else if (candidate == 0) {
        targetKind = 3;
        if (tracker->routeCursor.state != 0) {
            targetKind = 4;
        }
    } else {
        targetKind = 2;
        if (candidate != ((TrackerAimActorView *)(tracker->animation))) {
#line 135
            if (*((s32 *)(candidate->definition)) == 5) targetKind=5;
#line 136
            else if(candidate->objectId==1615) targetKind=7;
            else {
                targetKind=0;
                if(!g_world.visibilityEnabled) {
                    const s32 aimedAt = ((u32)candidate->flags & 0x300000U) != 0U
                        && ((TrackerAimActorView *)(((struct Runtime *)(candidate->player))->target)) == actor
                        && ((struct Runtime *)(candidate->player))->weaponState == 2;
                    if (aimedAt || (((u32)actor->targetFlags & 2U) != 0U && actor->objectId != 202)) targetKind = 1;
#line 141
                }
            }
        }
    }
    switch (targetKind) {
    case 6:
        pos = actor->pos;
        room = actor->room;
        break;
    case 4:
        approachLocation = Playerai_GetRouteCursorPoint((struct Cursor *)&tracker->routeCursor);
        pos = approachLocation->pos;
        room = approachLocation->room;
        break;
    case 3:
        pos = tracker->positionB0;
        room = tracker->surfaceBC;
        break;
    case 7:
        approach(actor,candidate,((TrackerAimActorView *)(tracker->anchorTarget)),&pos,&room);
#line 161
        break;
    case 1:
        resolvedRoom = CCollision_CopyPositionAndGetModelFlags(actor, candidate->pos, candidate->room, &pos);
#line 164
        room = (void *)(intptr_t)resolvedRoom;
        if (resolvedRoom == 0) {
        default:
            pos = candidate->pos;
            room = candidate->room;
        }
        break;
    }
    if (CCollision_CopyProbePosition(actor, pos, room, &hit) != 0) {
#line 173
        if (Region_IsPointInTriangleXZ(((struct Node75 *)(((LevelActor *)(actor))->model)), hit.x, hit.z) != 0) {
#line 174
            tracker->height90 = hit.y;
        } else {
            tracker->height90 = (f32) (hit.y + k_barrelTargetAimOffsets[0]);
        }
        Graphu64_SubtractVectors(&hit, &hit, &actor->pos);
        tracker->height8C = (f32) (Graphu64_GetHorizontalAngle(&hit) + k_barrelTargetAimOffsets[1]);
        return 1;
    }
    if (targetKind == 1) {
        tracker->height90 = pos.y;
        tracker->height8C = (f32) (actor->heading + Barrel_GetSignedAngleToPoint(actor, pos));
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

/* Picks the best target for an actor: the tracker's locked target (0x78) if it has one, otherwise
 * gathers up to two candidates (the tracker's own entry at 0x68 and the nearest player found around the
 * actor), keeps the nearest within g_barrelInitialBestTargetDistance that passes the territory/visibility tests
 * (Cbarrel_UpdateTrackerAim_CbarrelSelectcombattarget and a line-of-sight probe through CCollision_SweepPoint when requested), and remembers the
 * actor's position as the tracker's home when nothing qualified. */
LevelActor *Cbarrel_SelectCombatTarget(LevelActor *actor, Dest *tracker, s32 lineOfSight,
                                                   s32 combat) {
    LevelActor *candidates[128];
    ActorInstanceHeader saved;
    CVector3 target;
    LevelActor *best;
    LevelActor *candidate;
    f32 bestDistance;
    f32 distance;
    s32 count;
    s32 ok;
    s32 i;
    s32 blocked;

    if (tracker->lockedTarget != NULL) {
#line 234
        if (combat != 0) {
            Cbarrel_UpdateTrackerAim((TrackerAimActorView *)actor, tracker,
                             ((TrackerAimActorView *)(tracker->lockedTarget)));
#line 237
        }
        return ((LevelActor *)(tracker->lockedTarget));
#line 239
    }
    count = 0;
    best = 0;
    ok = 1;
    if (Cinema_IsSequenceInWindow() != 0) {
        ok = 0;
        if (Cinema_GetSequenceRequest() >= 10) {
            ok = Cinema_GetSequenceRequest() < 61;
        }
    }
    if (ok != 0) {
        if (combat != 0) {
            candidate = ((LevelActor *)(tracker->animation));
#line 252
            if (candidate != 0) {
                candidates[count++] = candidate;
            }
        }
        if (((u32)((s32 *)(actor->definition))[1] & 0x400U) == 0U) {
#line 257
            if (((u32)actor->flags & 0x300000U) != 0U) {
                candidate = Playerai_FindNearestLivePlayer(&g_gameSession.menu[0], actor->position0, ((void *)(actor->behavior.animation)));
#line 259
            } else {
                candidate = Playerai_FindNearestPlayer(&g_gameSession.menu[0], actor->position0);
            }
            if (candidate != 0 && ((SharedPlayer *)candidate)->runType != 0 && ((SharedPlayer *)candidate)->actionState != 1) {
                candidates[count++] = candidate;
            }
        }
        bestDistance = g_barrelInitialBestTargetDistance;
        best = 0;
        for (i = 0; i < count; i++) {
            candidate = candidates[i];
            distance = Barrel_GetEyeDistanceSquared(candidate, actor->position0);
            if (!(distance < bestDistance)) {
                continue;
            }
            if (combat != 0) {
                if (((s32 *)(actor->definition))[0] == 1 && tracker->motionPhase == 0) {
#line 287
                    continue;
                }
                if (Insthdr_HasActorTerritory(actor) != 0) {
                    f32 reach = Barrel_GetFlatDistanceSquared(candidate, tracker->positionB0);
                    f32 range = InstHdr_GetActorTerritoryRadius(actor);
                    if (range * InstHdr_GetActorTerritoryRadius(actor) <= reach) {
                        continue;
                    }
                }
                if (Cbarrel_UpdateTrackerAim((TrackerAimActorView *)actor, tracker,
                                     (TrackerAimActorView *)candidate) == 0) {
                    continue;
                }
            }
            if (lineOfSight != 0) {
                saved = *(ActorInstanceHeader *)actor;
                actor->position0.y += Gobjinst_GetActorHeight((LevelActor *)actor);
                actor->position0.y += candidate->eyeHeight;
                target = candidate->position0;
                target.y += Gobjinst_GetActorHeight((LevelActor *)candidate);
                target.y += candidate->eyeHeight;
                blocked = CCollision_SweepPoint(actor, actor->position0, target, &g_defaultProbeMotionSettings);
                if (((ActorInstanceHeader *)(g_currentActorInstance.actor)) == (ActorInstanceHeader *)candidate) {
                    blocked = 0;
                }
                *(ActorInstanceHeader *)actor = saved;
                if (blocked != 0) {
                    continue;
                }
            }
            bestDistance = distance;
            best = candidate;
        }
    }
    if (combat != 0 && best == 0 &&
        Cbarrel_UpdateTrackerAim((TrackerAimActorView *)actor, tracker, 0) == 0) {
        tracker->positionB0 = actor->position0;
        tracker->surfaceBC = ((LevelActor *)(actor))->model;
    }
    return best;
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
