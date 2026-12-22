#include <math.h>
#include "include_asm.h"
#include "COMMON/GROUP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"

/* 80243A80.CPP */
void CCollision_StoreContactResult(ActorMotion *);

void CCollision_ProjectSegmentOntoSurface(ActorMotion *, Polygon *);

void CCollision_ResetContactNormal(ActorMotion *);

void CCollision_ClearResultFlags(void);

void CCollision_UpdateSurfaceResponseFlags(ActorMotion *, MotionContactResult *);

void CCollision_UpdateMaterialFlags(ActorMotion *, MotionContactResult *);

void CCollision_UpdateModelSurfaceFlags(ActorMotion *, u16 *);

f32 CCollision_GetContactYaw(f32 *);

f32 InstHdr_GetActorReach(void *);

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate);

f32 Graphu64_GetTrianglePlaneHeight(void *, f32, f32);

f32 Region_GetPolygonHeight(void *, f32, f32);

void * Scene_ResolveFloorPolygon(void *, CVector3 *);

s32 CCollision_IntegrateGravityAndDrag(ActorMotion *motion);
s32 CCollision_ApplyMotionResponse(ActorMotion *motion);

extern void *g_collisionCurrentActor;


extern s32 g_collisionNoDetachSettingsSecond;


extern float k_collisionUpNormalY_de;

extern void CCollision_SetUniformSweepExtent(ActorMotion *actorMotion, f32 extent);

/* Moves an actor through collision queries and updates its contact flags and resolved position. */
/* Warning: Gap in callee-saved word stack region.
 * Saved: [0x2d0, 0x2d4, 0x2d8, 0x2dc, 0x2e0, 0x2e4, 0x2e8, 0x2f8, 0x2fc, 0x300, 0x304], gap at: 0x2ec. */
s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 pos, u32 *motionSettings) {
    ActorMotion frame;
    CCollisionInfo2_t floorProbe;
    Polygon groundQuery;
    f32 headingCosine;
    f32 surfaceCeilingHeight;
    f32 high;
    f32 count;
    f32 actorReach;
    f32 headingSine;
    f32 groundSeparation;
    s32 collisionFound;
    s32 flags;
    s32 motionContinuation;
    s32 repeatFloorProbe;
    s32 remainingIterations;
    s32 collisionCount;
    s32 unusedMovementState;
    s32 groundFollowEnabled;
    s32 peakMoveCount;
    s32 horizontalResponseTicks;
    s32 verticalResponseTicks;
    u16 *surface;
    u32 preProbeFlags;
    u32 settingsFlags;
    u32 floorProbeBaseFlags;
    u32 attachmentFlags;
    u32 loopMask;
    f32 dropDistance;
    LevelActor *attachedActor;
    s32 collisionOne;
    f32 hitY;
    f32 actorY;
    f32 savedY;

    __builtin_memset(&frame, 0, sizeof(frame));
    CCollision_ClearResultFlags();
    __builtin_memcpy(&((CCollisionResults *)g_collisionCurrentActor)->actorRoom, &actor->position1, 12);
    actor->motionState = actor->motionState & ~0x18;
    frame.actor = actor;
    motionContinuation = 0;
    if (actor->kind == 1) {
        motionContinuation = (u32) motionContinuation < ((u32)actor->flags & 0x300000);
    }
    frame.actorFlags = motionContinuation;
    actorReach = InstHdr_GetActorReach(actor);
    count = Gobjinst_GetActorRadius(actor);
    high = Gobjinst_GetActorHeight(actor);
    CCollision_SetSweepRange(&frame, actorReach, count, high, InstHdr_GetActorBaseOffset(actor));
    frame.start = actor->position0;
    frame.end = pos;
    frame.orientation = actor->position1;
    frame.floorPolygon = actor->model;
    groundFollowEnabled = 0;
    if ((*motionSettings & 0x200) && (actor->position1.y <= 0.0f)) {
        groundFollowEnabled = 1;
    }
    frame.grounded = groundFollowEnabled;
    frame.candidate = ((u32) *motionSettings >> 1) & 1;
    frame.candidateIndex = (((u32) actor->motionState >> 2) ^ 1) & 1;
    frame.orientationActive = 1;
    frame.flags = actor->motionState;
    frame.heightMargin = frame.height * k_collisionHeightMarginScale_de;
    frame.transitionActive = ((u32) *motionSettings >> 19) & 1;
    frame.motionSettings = (CCollisionInfo2_t *)motionSettings;
    CCollision_IntegrateGravityAndDrag(&frame);
    if ((frame.grounded != 0) && (frame.flags & 7) && !(frame.flags & 0x2000)) {
        frame.previousContactX = actor->floorDirection.x;
        __builtin_memcpy(&frame.previousContactBits, &actor->floorDirection.y, sizeof(frame.previousContactBits));
        frame.previousContactZ = actor->floorDirection.z;
        frame.groundProbeX = actor->position0.x;
        frame.groundProbeY = actor->floorHeight;
        frame.groundProbeZ = actor->position0.z;
        __builtin_memset(&groundQuery, 0, sizeof(groundQuery));
        groundQuery.vertices[0].x = frame.groundProbeX;
        groundQuery.vertices[0].y = frame.groundProbeY;
        groundQuery.vertices[0].z = frame.groundProbeZ;
        groundQuery.normal.x = frame.previousContactX;
        __builtin_memcpy(&groundQuery.normal.y, &frame.previousContactBits, sizeof(groundQuery.normal.y));
        groundQuery.normal.z = frame.previousContactZ;
        CCollision_ProjectSegmentOntoSurface(&frame, &groundQuery);
    }
    if ((frame.actorFlags != 0) || (frame.start.x != frame.end.x) || (frame.start.y != frame.end.y) || (unusedMovementState = 0, (frame.start.z != frame.end.z))) {
        peakMoveCount = ++g_collisionMovementCount;
        if (peakMoveCount < g_collisionPeakMovementCount) {
            peakMoveCount = g_collisionPeakMovementCount;
        }
        g_collisionPeakMovementCount = peakMoveCount;
        if (((void *)motionSettings != (void *)&g_supportingPlatformCollisionQuery) && (motionSettings != (u32 *)&g_collisionNoDetachSettingsSecond) && ((void *)motionSettings != (void *)&g_particleCollisionProbeResult) && ((void *)motionSettings != (void *)&g_collisionSurfaceExcludedFromTrace)) {
            actor->attached = 0;
            frame.flags &= ~0x7B;
        }
        frame.flags &= ~0x80;
        if (actor->kind == 1) {
            frame.heading = actor->yaw;
        } else {
            frame.heading = 0.0f;
        }
        headingSine = sinf(frame.heading);
        headingCosine = cosf(frame.heading);
        frame.flags &= ~0x2000;
        settingsFlags = *motionSettings;
        if (settingsFlags & 4) {
            remainingIterations = 1;
        } else if (settingsFlags & 0x800) {
            remainingIterations = 3;
        } else {
            if (actor->kind == 1) remainingIterations = 4;
            else remainingIterations = 1;
        }
        horizontalResponseTicks = remainingIterations;
        if (remainingIterations >= 3) {
            horizontalResponseTicks = 2;
        }
        frame.horizontalTicks = horizontalResponseTicks;
        verticalResponseTicks = remainingIterations + 1;
        if (verticalResponseTicks >= 4) {
            verticalResponseTicks = 3;
        }
        frame.verticalTicks = verticalResponseTicks;
        CCollision_ResetContactNormal(&frame);
        collisionCount = 0;
        loopMask = 0x80000;
        collisionOne = 1;
loop_34:
        if (*motionSettings & loopMask) {
            frame.floorPolygon = Scene_ResolveFloorPolygon(frame.floorPolygon, &frame.end);
        }
        collisionFound = CCollision_TraceActorMotion(&frame);
        motionContinuation = 0;
        if (collisionFound != 0) {
            if (frame.collisionState != collisionOne) {
                if (frame.collisionState == 4) {
                    if (((frame.normal.x * -headingSine) + (frame.normal.z * -headingCosine)) < k_collisionWallFacingDotLimit_de) {
                        frame.flags |= 0x80;
                        CCollision_UpdateSurfaceResponseFlags(&frame, (MotionContactResult *)&frame.collisionState);
                    }
                } else {
                    goto block_42;
                }
            } else {
                frame.candidate = 0;
block_42:
                frame.flags &= ~0x80;
            }
            CCollision_StoreContactResult(&frame);
            collisionCount += 1;
            motionContinuation = CCollision_ApplyMotionResponse(&frame);
            frame.start = frame.interpolated;
            frame.end = frame.position;
            frame.orientation = frame.projectedOrientation;
        } else {
            frame.start = frame.end;
        }
        remainingIterations -= 1;
        if (motionContinuation == 0) {
        } else if (remainingIterations != 0) {
            goto loop_34;
        }
        actor->position0 = frame.start;
        actor->position1 = frame.orientation;
        frame.flags &= ~4;
        if (*motionSettings & 0x40000) {
            frame.end = frame.start;
            frame.orientationActive = 0;
            frame.horizontalTicks = 0;
            frame.verticalTicks = 0;
            savedY = frame.end.y;
            dropDistance = k_collisionFloorProbeDrop_de;
            frame.end.y = savedY - dropDistance;
            floorProbe = g_playerCollisionProbe;
            frame.motionSettings = &floorProbe;
            floorProbeBaseFlags = floorProbe.dwFlags & 0xFFE7FFF7;
            floorProbe.dwFlags = floorProbeBaseFlags;
            floorProbe.dwFlags = floorProbeBaseFlags | (*motionSettings & 0x180008);
            frame.probeFlags = floorProbe.dwFlags;
            frame.transitionActive = 0;
            CCollision_ResetContactNormal(&frame);
            actor->floorDirection.x = 0.0f;
            actor->floorDirection.z = 0.0f;
            actor->floorDirection.y = k_collisionUpNormalY_de;
            actor->floorHeight = (f32) (actor->position0.y - dropDistance);
loop_49:
            if (CCollision_TraceActorMotion(&frame) != 0) {
                if (frame.mode == 7) {
                    frame.grounded = 0;
                }
                CCollision_ApplyMotionResponse(&frame);
                repeatFloorProbe = 0;
                actor->floorHeight = frame.interpolated.y;
                actor->floorDirection = frame.normal;
                actorY = actor->position0.y;
                hitY = frame.interpolated.y;
                groundSeparation = actorY - hitY;
                if ((frame.grounded != 0) && (groundSeparation < k_collisionGroundSnapDistance_de)) {
                    frame.grounded = 0;
                    actor->position1.y = 0.0f;
                    groundSeparation = actor->position1.y;
                    actor->position0.y = hitY;
                }
                if ((actor->position1.y <= 0.0f) && (groundSeparation < k_collisionGroundContactDistance_de)) {
                    if (frame.collisionState == 5) {
                        frame.flags |= 0x2004;
                        CCollision_UpdateMaterialFlags(&frame, (MotionContactResult *)&frame.collisionState);
                        repeatFloorProbe = 1;
                        frame.motionSettings->dwFlags &= ~8;
                    } else {
                        if (frame.collisionState < 5) goto no_attach;
                        if (frame.collisionState >= 10) goto no_attach;
                        if (frame.collisionState < 7) goto no_attach;
                        if (frame.hitActor->kind != 1) goto no_attach;
                        attachedActor = frame.hitActor;
                        actor->attached = attachedActor;
                        flags = attachedActor->flags;
                        attachedActor->flags = (s32) (flags | 0x20);
                        if (frame.actorFlags != 0) {
                            attachedActor->flags = (s32) (flags | 0x60);
                        }
                        attachmentFlags = (frame.flags & ~3) | 2;
                        goto attach_done;
no_attach:
                        attachmentFlags = frame.flags | 4;
attach_done:
                        frame.flags = attachmentFlags;
                    }
                }
                if (repeatFloorProbe != 0) {
                    frame.start = frame.interpolated;
                    goto block_71;
                }
            } else {
                repeatFloorProbe = 0;
block_71:
                if (repeatFloorProbe == 0) {

                } else {
                    goto loop_49;
                }
            }
        }
        preProbeFlags = frame.flags;
        frame.flags = preProbeFlags & ~0x100;
        if ((frame.candidate != 0) || (preProbeFlags & 0x80)) {
            frame.start = actor->position0;
            frame.end = actor->position0;
            frame.orientationActive = 0;
            frame.horizontalTicks = 0;
            frame.verticalTicks = 0;
            frame.motionSettings = (CCollisionInfo2_t *)&g_playerCollisionProbe.dwFlags;
            frame.end.x -= headingSine * k_collisionWallProbeReach_de;
            frame.end.z -= headingCosine * k_collisionWallProbeReach_de;
            CCollision_ResetContactNormal(&frame);
            if ((CCollision_TraceActorMotion(&frame) != 0) && (frame.collisionState == 4)) {
                if (frame.candidate != 0) {
                    CCollision_ApplyMotionResponse(&frame);
                    actor->position0.x = frame.interpolated.x;
                    actor->position0.z = frame.interpolated.z;
                    frame.flags |= 0x100;
                    CCollision_UpdateSurfaceResponseFlags(&frame, (MotionContactResult *)&frame.collisionState);
                    if (actor->kind == 1) {
                        Graphu64_EaseValueToward(&frame.heading, frame.heading - Graphu64_GetWrappedDifference(frame.heading, CCollision_GetContactYaw((f32 *) &frame.collisionState)), 0.9f);
                        actor->yaw = frame.heading;
                    }
                }
            } else {
                frame.flags &= ~0x80;
            }
        }
        if (*motionSettings & 0x80000) {
            surface = Scene_ResolveFloorPolygon(frame.floorPolygon, &actor->position0);
            frame.flags &= ~0x5000;
            if ((surface != 0) && ((surface[1] & 0x41) == 0x41) && (Region_GetPolygonHeight(surface, actor->position0.x, actor->position0.z) <= actor->position0.y)) {
                surfaceCeilingHeight = Graphu64_GetTrianglePlaneHeight(surface, actor->position0.x, actor->position0.z);
                if (actor->position0.y <= surfaceCeilingHeight) {
                    frame.flags |= 0x4000;
                }
                surfaceCeilingHeight += frame.heightMargin;
                if (actor->position0.y <= surfaceCeilingHeight) {
                    frame.flags |= 0x1000;
                }
                CCollision_UpdateModelSurfaceFlags(&frame, surface);
            }
            actor->model = surface;
        }
        actor->motionState = frame.flags;
        return collisionCount;
    }
    return 0;
}

/* One sweep of a motion through the collision world: the caller has set the extents of the motion. */
static s32 Unicol_RunSweep(LevelActor *object, ActorMotion *out, CVector3 first, CVector3 second, CCollisionInfo2_t *settings) {
    s32 count;
    s32 active;
    s32 result;
    s32 next;
    s32 maximum;
    s32 flags;

    CCollision_ClearResultFlags();
    if (first.x == second.x && first.y == second.y && first.z == second.z) {
        return 0;
    }

    g_collisionSweepCount += 1;
    maximum = g_collisionPeakSweepCount;
    next = g_collisionSweepCount;
    if (next < maximum) {
        next = maximum;
    }
    g_collisionPeakSweepCount = next;

    out->actor = object;
    if (object != 0) {
        s32 value = 0;
        if (object->kind == 1) {
            flags = object->flags;
            flags &= 0x300000;
            value = flags != 0;
        }
        out->actorFlags = value;
    } else {
        out->actorFlags = 0;
    }

    out->start = first;
    out->end = second;
    out->grounded = 0;
    out->candidate = 0;
    out->candidateIndex = 0;
    out->orientationActive = 0;
    out->heightMargin = 0.0f;
    out->motionSettings = settings;
    out->floorPolygon = 0;
    out->horizontalTicks = 0;
    out->verticalTicks = 0;
    CCollision_ResetContactNormal(out);

    active = 1;
    count = 0;
    do {
        if (CCollision_TraceActorMotion(out) != 0) {
            CCollision_StoreContactResult(out);
            count += 1;
            result = CCollision_ApplyMotionResponse(out);
            out->start = out->interpolated;
            out->end = out->position;
            out->orientation = out->projectedOrientation;
            active -= 1;
        } else {
            result = 0;
            out->start = out->end;
            active -= 1;
        }
    } while (result != 0 && active != 0);
    return count;
}

s32 CCollision_SweepPoint(LevelActor *actor, CVector3 startPosition, CVector3 desired, CCollisionInfo2_t *motionSettings) {
    ActorMotion work;

    __builtin_memset(&work, 0, sizeof(work));
    CCollision_SetUniformSweepExtent(&work, 0.0f);
    return Unicol_RunSweep(actor, &work, startPosition, desired, motionSettings);
}

s32 CCollision_SweepUniformExtent(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *sweepSurfaceSettings,
                   f32 sweepExtent) {
    ActorMotion work;

    __builtin_memset(&work, 0, sizeof(work));
    CCollision_SetUniformSweepExtent(&work, sweepExtent);
    return Unicol_RunSweep(actor, &work, startPosition, endPosition, sweepSurfaceSettings);
}

/* Every caller passes the reach, radius and height as three f32 arguments: a CVector3 parameter would take them in the
 * XMM registers packed two to one. */
s32 Unicol_SweepActorMotion(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *motionSettings,
                  f32 reach, f32 radius, f32 height, f32 baseOffset) {
    ActorMotion work;

    __builtin_memset(&work, 0, sizeof(work));
    CCollision_SetSweepRange(&work, reach, radius, height, baseOffset);
    return Unicol_RunSweep(actor, &work, startPosition, endPosition, motionSettings);
}

s32 CCollision_SweepWithWorkBuffer(LevelActor *actor, ActorMotion *motionWork, CVector3 first, CVector3 second,
                   CCollisionInfo2_t *motionSettings) {
    return Unicol_RunSweep(actor, motionWork, first, second, motionSettings);
}

#if defined(VERSION_US)
char s_UnicolCTERJUGGERNText[12] =
    "CTER_JUGGERN";
#endif

/* 800C8710_13.CPP */
const float k_UnicolEncodedWordsBlock1[7] = {
    -0.45f, -0.7071f, 204.79999f, 1.0f, 51.199997f, 1.024f,
    51.199997f,
};

#if defined(VERSION_EU_X)
unsigned int k_UnicolEncodedWordsBlock10[1] = {
    0x4F000000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_UnicolEncodedWordsBlock8[1] = {
    0x26730008,
};
#endif

#if defined(VERSION_DE)
unsigned int k_UnicolNegativeHalfWords[1] = {
    0xBF000000,
};
#endif
