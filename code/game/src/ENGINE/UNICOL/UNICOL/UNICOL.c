#include <math.h>
#include "include_asm.h"
#include "COMMON/GROUP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "ENGINE/UNICOL/UNICOL/UNICOL.H"

/* 80243A80.CPP */
void CCollision_StoreContactResult(ActorMotion *);

void CCollision_ProjectSegmentOntoSurface(ActorMotion *, SurfaceHit *);

void CCollision_ResetContactNormal(ActorMotion *);

void CCollision_ClearResultFlags(void);

void CCollision_UpdateSurfaceResponseFlags(ActorMotion *, MotionContactResult *);

void CCollision_UpdateMaterialFlags(ActorMotion *, MotionContactResult *);

void CCollision_UpdateModelSurfaceFlags(ActorMotion *, u16 *);

f32 CCollision_GetContactYaw(f32 *);

f32 InstHdr_GetActorReach(void *);

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);

f32 Graphu64_GetTrianglePlaneHeight(void *, f32, f32);

f32 Region_GetPolygonHeight(void *, f32, f32);

void * Scene_ResolveFloorPolygon(void *, CVector3 *);

s32 CCollision_IntegrateGravityAndDrag(ActorMotion *motion, f32 frameStep);
s32 CCollision_ApplyMotionResponse(ActorMotion *motion);



extern struct CCollisionInfo2_t g_collisionNoDetachSettingsSecond;


extern float k_collisionUpNormalY_de;

extern void CCollision_SetUniformSweepExtent(ActorMotion *actorMotion, f32 extent);

/* The direction a motion probes ahead along. */
typedef struct Heading {
    f32 sine;
    f32 cosine;
} Heading;

/* Fills a motion with the extents and state of its actor and integrates gravity and drag. */
static void setup_motion(ActorMotion *frame, LevelActor *actor, CVector3 pos, u32 *motionSettings, f32 frameStep) {
    CCollision_ClearResultFlags();
    g_collisionCurrentActor->direction = actor->position1;
    actor->motionState = (s32)((u32)actor->motionState & ~0x18u);
    frame->actor = actor;
    frame->actorFlags = 0;
    if (actor->kind == 1) {
        frame->actorFlags = ((u32)actor->flags & 0x300000u) != 0;
    }
    const f32 reach = InstHdr_GetActorReach(actor);
    const f32 radius = Gobjinst_GetActorRadius(actor);
    const f32 high = Gobjinst_GetActorHeight(actor);
    CCollision_SetSweepRange(frame, reach, radius, high, InstHdr_GetActorBaseOffset(actor));
    frame->start = actor->position0;
    frame->end = pos;
    frame->orientation = actor->position1;
    frame->floorPolygon = actor->model;
    frame->grounded = (*motionSettings & 0x200u) && (actor->position1.y <= 0.0f);
    frame->candidate = (s32)((*motionSettings >> 1u) & 1u);
    frame->candidateIndex = (s32)((((u32) actor->motionState >> 2u) ^ 1u) & 1u);
    frame->orientationActive = 1;
    frame->flags = (u32)actor->motionState;
    frame->heightMargin = frame->height * k_collisionHeightMarginScale_de;
    frame->transitionActive = (s32)((*motionSettings >> 19u) & 1u);
    frame->motionSettings = (CCollisionInfo2_t *)motionSettings;
    CCollision_IntegrateGravityAndDrag(frame, frameStep);
}

/* A grounded actor first follows the surface it stood on. */
static void follow_ground(ActorMotion *frame, const LevelActor *actor) {
    SurfaceHit groundQuery;

    if ((frame->grounded == 0) || !(frame->flags & 7u) || (frame->flags & 0x2000u)) {
        return;
    }
    frame->previousContactX = actor->floorDirection.x;
    __builtin_memcpy(&frame->previousContactBits, &actor->floorDirection.y, sizeof(frame->previousContactBits));
    frame->previousContactZ = actor->floorDirection.z;
    frame->groundProbeX = actor->position0.x;
    frame->groundProbeY = actor->floorHeight;
    frame->groundProbeZ = actor->position0.z;
    __builtin_memset(&groundQuery, 0, sizeof(groundQuery));
    groundQuery.vertices[0].x = frame->groundProbeX;
    groundQuery.vertices[0].y = frame->groundProbeY;
    groundQuery.vertices[0].z = frame->groundProbeZ;
    groundQuery.normal.x = frame->previousContactX;
    __builtin_memcpy(&groundQuery.normal.y, &frame->previousContactBits, sizeof(groundQuery.normal.y));
    groundQuery.normal.z = frame->previousContactZ;
    CCollision_ProjectSegmentOntoSurface(frame, &groundQuery);
}

static bool has_motion(const ActorMotion *frame) {
    const bool shifted = (frame->start.x != frame->end.x) || (frame->start.y != frame->end.y);
    return frame->actorFlags != 0 || shifted || (frame->start.z != frame->end.z);
}

/* The queries of the platforms and particles leave an actor on what it rides. */
static bool keeps_attachment(const u32 *motionSettings) {
    const void *query = motionSettings;
    const bool support = query == (const void *)&g_supportingPlatformCollisionQuery || query == (const void *)&g_collisionNoDetachSettingsSecond;
    return support || query == (const void *)&g_particleCollisionProbeResult || query == (const void *)&g_collisionSurfaceExcludedFromTrace;
}

/* The most responses one motion takes. */
static s32 response_limit(const LevelActor *actor, u32 settingsFlags) {
    if (settingsFlags & 4u) {
        return 1;
    }
    if (settingsFlags & 0x800u) {
        return 3;
    }
    return actor->kind == 1 ? 4 : 1;
}

/* Counts the motion, lets go of what the actor rode and sets its heading and response budget. */
static Heading begin_motion(ActorMotion *frame, LevelActor *actor, const u32 *motionSettings, s32 iterations) {
    Heading heading;
    s32 peak = ++g_collisionMovementCount;

    if (peak < g_collisionPeakMovementCount) {
        peak = g_collisionPeakMovementCount;
    }
    g_collisionPeakMovementCount = peak;
    if (!keeps_attachment(motionSettings)) {
        actor->attached = 0;
        frame->flags &= ~0x7Bu;
    }
    frame->flags &= ~0x80u;
    frame->heading = 0.0f;
    if (actor->kind == 1) {
        frame->heading = actor->yaw;
    }
    heading.sine = sinf(frame->heading);
    heading.cosine = cosf(frame->heading);
    frame->flags &= ~0x2000u;
    frame->horizontalTicks = iterations >= 3 ? 2 : iterations;
    frame->verticalTicks = iterations + 1 >= 4 ? 3 : iterations + 1;
    CCollision_ResetContactNormal(frame);
    return heading;
}

/* Marks a wall met head on, and clears that mark for every other contact. */
static void mark_contact(ActorMotion *frame, Heading heading) {
    if (frame->collisionState == 1) {
        frame->candidate = 0;
    }
    if (frame->collisionState != 4) {
        frame->flags &= ~0x80u;
        return;
    }
    if (((frame->normal.x * -heading.sine) + (frame->normal.z * -heading.cosine)) < k_collisionWallFacingDotLimit_de) {
        frame->flags |= 0x80u;
        CCollision_UpdateSurfaceResponseFlags(frame, (MotionContactResult *)&frame->collisionState);
    }
}

/* Traces the motion and answers its contacts until none is left or the budget ends. Gives the number of contacts. */
static s32 run_motion(ActorMotion *frame, const u32 *motionSettings, Heading heading, s32 iterations) {
    s32 collisionCount = 0;
    s32 continues;

    do {
        if (*motionSettings & 0x80000u) {
            frame->floorPolygon = Scene_ResolveFloorPolygon(frame->floorPolygon, &frame->end);
        }
        continues = 0;
        if (CCollision_TraceActorMotion(frame) != 0) {
            mark_contact(frame, heading);
            CCollision_StoreContactResult(frame);
            collisionCount += 1;
            continues = CCollision_ApplyMotionResponse(frame);
            frame->start = frame->interpolated;
            frame->end = frame->position;
            frame->orientation = frame->projectedOrientation;
        } else {
            frame->start = frame->end;
        }
        iterations -= 1;
    } while (continues != 0 && iterations != 0);
    return collisionCount;
}

/* Stands the actor on the floor it met, riding a fighter when it met one from above. Gives the new motion flags. */
static u32 stand_on(const ActorMotion *frame, LevelActor *actor) {
    const bool rider = frame->collisionState >= 7 && frame->collisionState < 10;

    if (!rider || frame->hitActor->kind != 1) {
        return frame->flags | 4u;
    }
    LevelActor *attachedActor = frame->hitActor;
    actor->attached = attachedActor;
    const u32 flags = (u32)attachedActor->motionState;
    attachedActor->motionState = (s32) (flags | 0x20u);
    if (frame->actorFlags != 0) {
        attachedActor->motionState = (s32) (flags | 0x60u);
    }
    return (frame->flags & ~3u) | 2u;
}

/* Takes what the floor probe met. Tells whether to probe again, below a water surface. */
static bool land_on_floor(ActorMotion *frame, LevelActor *actor) {
    if (frame->mode == 7) {
        frame->grounded = 0;
    }
    CCollision_ApplyMotionResponse(frame);
    actor->floorHeight = frame->interpolated.y;
    actor->floorDirection = frame->normal;
    const f32 hitY = frame->interpolated.y;
    f32 separation = actor->position0.y - hitY;
    if ((frame->grounded != 0) && (separation < k_collisionGroundSnapDistance_de)) {
        frame->grounded = 0;
        actor->position1.y = 0.0f;
        separation = actor->position1.y;
        actor->position0.y = hitY;
    }
    if (!((actor->position1.y <= 0.0f) && (separation < k_collisionGroundContactDistance_de))) {
        return false;
    }
    if (frame->collisionState == 5) {
        frame->flags |= 0x2004u;
        CCollision_UpdateMaterialFlags(frame, (MotionContactResult *)&frame->collisionState);
        frame->motionSettings->dwFlags &= ~8u;
        return true;
    }
    frame->flags = stand_on(frame, actor);
    return false;
}

/* Probes down for the floor under the actor. The probe settings stay in the motion, so the caller owns them. */
static void probe_floor(ActorMotion *frame, LevelActor *actor, const u32 *motionSettings, CCollisionInfo2_t *floorProbe) {
    bool again;

    frame->end = frame->start;
    frame->orientationActive = 0;
    frame->horizontalTicks = 0;
    frame->verticalTicks = 0;
    const f32 dropDistance = k_collisionFloorProbeDrop_de;
    frame->end.y = frame->end.y - dropDistance;
    *floorProbe = g_playerCollisionProbe;
    frame->motionSettings = floorProbe;
    const u32 baseFlags = floorProbe->dwFlags & 0xFFE7FFF7u;
    floorProbe->dwFlags = baseFlags | (*motionSettings & 0x180008u);
    frame->probeFlags = floorProbe->dwFlags;
    frame->transitionActive = 0;
    CCollision_ResetContactNormal(frame);
    actor->floorDirection.x = 0.0f;
    actor->floorDirection.z = 0.0f;
    actor->floorDirection.y = k_collisionUpNormalY_de;
    actor->floorHeight = (f32) (actor->position0.y - dropDistance);
    do {
        again = CCollision_TraceActorMotion(frame) != 0 && land_on_floor(frame, actor);
        if (again) {
            frame->start = frame->interpolated;
        }
    } while (again);
}

/* Probes ahead for a wall, to push off it or to drop the mark of a wall no longer there. */
static void probe_wall(ActorMotion *frame, LevelActor *actor, Heading heading, f32 frameStep) {
    frame->start = actor->position0;
    frame->end = actor->position0;
    frame->orientationActive = 0;
    frame->horizontalTicks = 0;
    frame->verticalTicks = 0;
    frame->motionSettings = (CCollisionInfo2_t *)&g_playerCollisionProbe.dwFlags;
    frame->end.x -= heading.sine * k_collisionWallProbeReach_de;
    frame->end.z -= heading.cosine * k_collisionWallProbeReach_de;
    CCollision_ResetContactNormal(frame);
    if (!((CCollision_TraceActorMotion(frame) != 0) && (frame->collisionState == 4))) {
        frame->flags &= ~0x80u;
        return;
    }
    if (frame->candidate == 0) {
        return;
    }
    CCollision_ApplyMotionResponse(frame);
    actor->position0.x = frame->interpolated.x;
    actor->position0.z = frame->interpolated.z;
    frame->flags |= 0x100u;
    CCollision_UpdateSurfaceResponseFlags(frame, (MotionContactResult *)&frame->collisionState);
    if (actor->kind == 1) {
        Graphu64_EaseValueToward(&frame->heading, frame->heading - Graphu64_GetWrappedDifference(frame->heading, CCollision_GetContactYaw((f32 *) &frame->collisionState)), 0.9f, frameStep);
        actor->yaw = frame->heading;
    }
}

/* Notes the floor polygon the actor ends over and how far under its ceiling it is. */
static void settle_floor_surface(ActorMotion *frame, LevelActor *actor) {
    u16 *surface = Scene_ResolveFloorPolygon(frame->floorPolygon, &actor->position0);

    frame->flags &= ~0x5000u;
    if ((surface != 0) && ((surface[1] & 0x41u) == 0x41u) && (Region_GetPolygonHeight(surface, actor->position0.x, actor->position0.z) <= actor->position0.y)) {
        f32 ceiling = Graphu64_GetTrianglePlaneHeight(surface, actor->position0.x, actor->position0.z);
        if (actor->position0.y <= ceiling) {
            frame->flags |= 0x4000u;
        }
        ceiling += frame->heightMargin;
        if (actor->position0.y <= ceiling) {
            frame->flags |= 0x1000u;
        }
        CCollision_UpdateModelSurfaceFlags(frame, surface);
    }
    actor->model = surface;
}

/* Moves an actor through collision queries and updates its contact flags and resolved position. */
s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 pos, u32 *motionSettings, f32 frameStep) {
    ActorMotion frame;
    CCollisionInfo2_t floorProbe;

    __builtin_memset(&frame, 0, sizeof(frame));
    setup_motion(&frame, actor, pos, motionSettings, frameStep);
    follow_ground(&frame, actor);
    if (!has_motion(&frame)) {
        return 0;
    }
    const s32 iterations = response_limit(actor, *motionSettings);
    const Heading heading = begin_motion(&frame, actor, motionSettings, iterations);
    const s32 collisionCount = run_motion(&frame, motionSettings, heading, iterations);
    actor->position0 = frame.start;
    actor->position1 = frame.orientation;
    frame.flags &= ~4u;
    if (*motionSettings & 0x40000u) {
        probe_floor(&frame, actor, motionSettings, &floorProbe);
    }
    const u32 preProbeFlags = frame.flags;
    frame.flags = preProbeFlags & ~0x100u;
    if ((frame.candidate != 0) || (preProbeFlags & 0x80u)) {
        probe_wall(&frame, actor, heading, frameStep);
    }
    if (*motionSettings & 0x80000u) {
        settle_floor_surface(&frame, actor);
    }
    actor->motionState = (s32)frame.flags;
    return collisionCount;
}

/* One sweep of a motion through the collision world: the caller has set the extents of the motion. */
static s32 Unicol_RunSweep(LevelActor *object, ActorMotion *out, CVector3 first, CVector3 second, CCollisionInfo2_t *settings) {
    s32 count;
    s32 active;
    s32 result;
    s32 next;
    s32 maximum;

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
            value = ((u32)object->flags & 0x300000u) != 0;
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


/* 800C8710_13.CPP */
const float k_UnicolEncodedWordsBlock1[7] = {
    -0.45f, -0.7071f, 204.79999f, 1.0f, 51.199997f, 1.024f,
    51.199997f,
};



