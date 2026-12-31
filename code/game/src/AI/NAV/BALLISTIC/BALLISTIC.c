#include <math.h>
#include "include_asm.h"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/ACTORREC.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "TYPES.H"
#include "SYSTEM/DEFS.H"
#include "RENDER/GETPACKSECTION.H"
#include "MATH/DOUBLEBITS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "AI/NAV/BALLISTIC/BALLISTIC.H"



/* The most sweeps one arc test makes. */
#define NAV_ARC_SAMPLE_LIMIT 4096.0f

f32 Rumble_SamplePackedFloatRange(s32 packedRange);

s32 Nav_IsBallisticArcObstructed(AiController *actor, f32 scale, f32 lateral);



extern s32 CCollision_SweepPoint(InstanceHdr *actorStorage, CVector3 current, CVector3 desired,
                          void *collisionInfo);

/* The 45 degree quadrant of a pitch, from 0 (steepest upward) to 3. */
static s32 Nav_PitchQuadrant(f32 pitch) {
    if (45.0f < pitch) {
        return 0;
    }
    if (pitch > 0.0f) {
        return 1;
    }
    return -45.0f < pitch ? 2 : 3;
}

/* Restarts the pitch search inside one quadrant. */
static void Nav_SearchQuadrant(AiController *actor, s32 quadrant) {
    actor->pitchSearchStep = quadrant;
    actor->upperPitchBound = (f32) (90.0f - ((f32) quadrant * 45.0f));
    actor->lowerPitchBound = (f32) (45.0f - ((f32) quadrant * 45.0f));
}

/* Stores the distance to the target and returns its flat and height parts. */
static void Nav_MeasureTarget(AiController *actor, f32 *horizontal, f32 *height) {
    const CVector3 current = ((const LevelActor *)actor->player)->position0;
    const f32 deltaX = actor->targetPosition.x - current.x;
    const f32 deltaY = actor->targetPosition.y - current.y;
    const f32 deltaZ = actor->targetPosition.z - current.z;

    actor->distance = sqrtf((deltaX * deltaX) + (deltaY * deltaY) + (deltaZ * deltaZ));
    *height = deltaY;
    *horizontal = sqrtf((deltaX * deltaX) + (deltaZ * deltaZ));
}

/* The pitch in degrees that points straight at the target. */
static f32 Nav_ElevationTo(f32 height, f32 horizontal) {
    if (horizontal == 0.0f) {
        return height < 0.0f ? -90.0f : 90.0f;
    }
    return atan2f(height, horizontal) * 57.2957764f;
}

static void Nav_SetAimStage(AiController *actor, s32 initialized, s32 pending, s32 complete) {
    actor->trajectoryInitialized = initialized;
    actor->trajectoryPending = pending;
    actor->trajectoryComplete = complete;
}

/* The first call for a weapon: arcing weapons set up the search, the rest aim straight at the target. */
static s32 Nav_StartAim(AiController *actor, s32 weapon) {
    f32 horizontal;
    f32 height;

    Nav_MeasureTarget(actor, &horizontal, &height);
    switch (weapon) {
    case 10:
    case 12:
        Nav_SetAimStage(actor, 1, 1, 0);
        break;
    case 6:
    case 8:
        Nav_SetAimStage(actor, 11, 0, 1);
        break;
    case 9:
        Nav_SetAimStage(actor, 1, 1, 1);
        break;
    default:
        actor->initialPitch = Nav_ElevationTo(height, horizontal);
        actor->trajectoryPending = 0;
        actor->trajectoryComplete = 0;
        actor->previousPitch = actor->initialPitch;
        actor->previousPitchDelta = actor->pitchDelta = 0.0f;
        return 1;
    }
    actor->targetPitch = Nav_ElevationTo(height, horizontal);
    actor->previousPitch = actor->targetPitch;
    actor->pitchSearchStep = Nav_PitchQuadrant(actor->targetPitch);
    actor->upperPitchBound = 90.0f - ((f32) actor->pitchSearchStep * 45.0f);
    actor->lowerPitchBound = actor->targetPitch;
    actor->targetPitch = (actor->upperPitchBound + actor->lowerPitchBound) * 0.5f;
    if (actor->trajectoryPending != 0) {
        actor->previousPitch = actor->targetPitch;
    }
    return 0;
}

/* The resource of the projectile whose arc the current search stage tests, or 0. */
static u32 Nav_ArcResourceKey(const AiController *actor, s32 weapon) {
    if (actor->trajectoryInitialized < 11) {
        switch (weapon) {
        case 2:
        case 9:
        case 10:
        case 12:
            return 302;
        default:
            return 0;
        }
    }
    return weapon == 6 || weapon == 8 || weapon == 9 ? 302 : 0;
}

/* Reads the launch speed and gravity of a projectile. Returns false when the pack lacks it. */
static bool Nav_ReadBallistics(u32 resourceKey, f32 *speed, f32 *gravity) {
    s32 first;
    s32 last;
    s32 *resource = (s32 *)(g_world.batchSlotPool.resource);
    BallisticResourceKeys *keys = (void *)GetPackSection(resource, 1);

    if (Defs_FindSortedGroupRange(keys->keys, keys->count, resourceKey, &first, &last) == 0) {
        return false;
    }
    BallisticResourceRecords *records = (void *)GetPackSection(resource, 2);
    EffectEntry *record = records->records;
    record += first;
    const BallisticParams *speeds = ((BallisticParams *)(Effect_PackRef(resource, record->physicsRef)));
    *speed = Rumble_SamplePackedFloatRange((s32)(((u32)speeds->speedHi << 16U) | (u32)speeds->speedLo));
    const BallisticParams *gravities = ((BallisticParams *)(Effect_PackRef(resource, record->physicsRef)));
    *gravity = Rumble_SamplePackedFloatRange((s32)(((u32)gravities->gravityHi << 16U) | (u32)gravities->gravityLo));
    return true;
}

/* The arc reaches the target: an obstructed one tries a flatter quadrant, a first of two arcs starts the second. */
static s32 Nav_AcceptArc(AiController *actor, f32 speed, f32 gravity) {
    if (Nav_IsBallisticArcObstructed(actor, speed, gravity) != 0 && actor->pitchSearchStep > 0) {
        Nav_SearchQuadrant(actor, actor->pitchSearchStep - 1);
        actor->trajectoryInitialized = actor->trajectoryPending != 0 ? 1 : 11;
        return 0;
    }
    actor->pitchDelta = (f32) (actor->targetPitch - actor->initialPitch);
    if ((actor->trajectoryPending != 0) && (actor->trajectoryComplete != 0)) {
        actor->trajectoryInitialized = 11;
        actor->trajectoryPending = 0;
        Nav_SearchQuadrant(actor, Nav_PitchQuadrant(actor->previousPitch));
        return 0;
    }
    actor->trajectoryPending = 0;
    actor->trajectoryComplete = 0;
    actor->trajectoryInitialized = (s32) (actor->trajectoryInitialized + 1);
    return 1;
}

/* The arc misses: bisect again, or end the stage once its tries are spent. */
static s32 Nav_NarrowArc(AiController *actor, f32 arcHeight, f32 targetHeight) {
    const s32 next = actor->trajectoryInitialized + 1;

    if (next == 11) {
        actor->trajectoryPending = 0;
        actor->trajectoryInitialized = next;
        actor->pitchDelta = (f32) (actor->targetPitch - actor->initialPitch);
        Nav_SearchQuadrant(actor, Nav_PitchQuadrant(actor->previousPitch));
        if (actor->trajectoryComplete == 0) {
            actor->trajectoryInitialized = 0;
        }
        return actor->trajectoryComplete == 0;
    }
    if (next >= 21) {
        actor->trajectoryPending = 0;
        actor->trajectoryComplete = 0;
        actor->trajectoryInitialized = next;
        actor->previousPitchDelta = (f32) (actor->targetPitch - actor->previousPitch);
        return 1;
    }
    if (actor->pitchSearchStep >= 0 && actor->pitchSearchStep <= 3) {
        /* A short arc raises the low bound, except in the steepest quadrant, where it lowers the high one. */
        if ((arcHeight < (targetHeight - 1.0f)) == (actor->pitchSearchStep == 0)) {
            actor->upperPitchBound = actor->targetPitch;
        } else {
            actor->lowerPitchBound = actor->targetPitch;
        }
    }
    actor->trajectoryInitialized = next;
    actor->targetPitch = (actor->upperPitchBound + actor->lowerPitchBound) * 0.5f;
    return 0;
}

/* Refine a launch angle by testing a ballistic arc against the destination.
 * State 0 initializes the bounds; later calls bisect the chosen quadrant. */
s32 Nav_RefineBallisticAim(AiController *actor) {
    const s32 weapon = ((const SharedPlayer *)actor->player)->selectedWeapon;
    f32 horizontal;
    f32 height;
    f32 speed;
    f32 gravity;

    if (weapon != actor->trajectoryMode) {
        actor->trajectoryInitialized = 0;
        actor->trajectoryMode = weapon;
    }
    if (actor->trajectoryInitialized == 0) {
        return Nav_StartAim(actor, weapon);
    }
    if (actor->trajectoryInitialized >= 21) {
        Nav_SetAimStage(actor, 0, 0, 0);
        return 1;
    }
    const u32 resourceKey = Nav_ArcResourceKey(actor, weapon);
    if (actor->trajectoryInitialized >= 11) {
        actor->trajectoryPending = 0;
    }
    if (!Nav_ReadBallistics(resourceKey, &speed, &gravity)) {
        Nav_SetAimStage(actor, 0, 0, 0);
        return 1;
    }
    Nav_MeasureTarget(actor, &horizontal, &height);
    const f32 angleCosine = cosf(actor->targetPitch * 0.0174532942f);
    const f32 arcHeight = (tanf(actor->targetPitch * 0.0174532942f) * horizontal) +
                          ((gravity * (horizontal * horizontal)) / (2.0f * (speed * speed) * (angleCosine * angleCosine)));
    if (((height - 1.0f) <= arcHeight) && (arcHeight <= (height + 1.0f))) {
        return Nav_AcceptArc(actor, speed, gravity);
    }
    return Nav_NarrowArc(actor, arcHeight, height);
}

s32 Nav_IsBallisticArcObstructed(AiController *actor, f32 scale, f32 lateral) {
    CVector3 current;
    CVector3 desired;
    CVector3 delta;
    CVector3 acceleration;
    f32 invDuration;
    f32 total;
    f32 segment;
    f32 elapsed;
    f32 accelScale;
    f32 accelX;
    f32 accelY;
    f32 accelZ;
    s32 count;
    s32 i;

    if (actor == 0 || actor->distance == 0.0f) {
        return 0;
    }

    invDuration = g_ballisticInverseDistanceScale / actor->distance;
    delta.x = (actor->targetPosition.x - ((LevelActor *)actor->player)->position0.x) * invDuration;
    delta.x *= scale * cosf(actor->targetPitch);
    delta.z = (actor->targetPosition.z - ((LevelActor *)actor->player)->position0.z) * invDuration;
    delta.z *= scale * cosf(actor->targetPitch);
    delta.y = scale * sinf(actor->targetPitch);

    acceleration.x = 0.0f;
    acceleration.y = lateral;
    acceleration.z = 0.0f;

    total = (scale * cosf(actor->targetPitch)) / actor->distance;
    if (total == 0.0f || !isfinite(total)) {
        return 0;
    }
    /* A target almost on the shooter asks for more sweeps than a frame has time for, or than an int holds. */
    count = (s32)(fminf(fmaxf(total * g_ballisticArcSampleRate, -NAV_ARC_SAMPLE_LIMIT), NAV_ARC_SAMPLE_LIMIT));
    if (count == 0) {
        return 0;
    }

    segment = total / (f32)count;
    current = ((LevelActor *)actor->player)->position0;
    accelScale = segment * segment * g_ballisticAccelerationScale;
    accelX = acceleration.x * accelScale;
    accelY = acceleration.y * accelScale;
    accelZ = acceleration.z * accelScale;

    desired.x = current.x + delta.x * segment + accelX;
    desired.y = current.y + delta.y * segment + accelY;
    desired.z = current.z + delta.z * segment + accelZ;

    elapsed = segment;

    if (CCollision_SweepPoint(actor->player, current, desired, &g_particleCollisionProbeResult) != 0 &&
        (unsigned)(g_collisionCurrentActor->kind - 7) >= 2) {
        return 1;
    }

    i = 0;
    delta.x += acceleration.x * elapsed;
    delta.y += acceleration.x * elapsed;
    delta.z += acceleration.x * elapsed;
    elapsed += segment;

    while (i < count) {
        current = desired;
        desired.x = current.x + delta.x * elapsed + accelX;
        desired.y = current.y + delta.y * elapsed + accelY;
        desired.z = current.z + delta.z * elapsed + accelZ;

        if (CCollision_SweepPoint(actor->player, current, desired, &g_particleCollisionProbeResult) != 0 &&
            (unsigned)(g_collisionCurrentActor->kind - 7) >= 2) {
            return 1;
        }

        delta.x += acceleration.x * elapsed;
        delta.y += acceleration.x * elapsed;
        delta.z += acceleration.x * elapsed;
        elapsed += segment;
        i++;
    }
    return 0;
}

#if defined(VERSION_DE)
unsigned int k_BallisticEncodedWords[3] = {
    0x6F857BAC, 0x71EB24F7, 0xCE54520A,
};
#endif
