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

/* Refine a launch angle by testing a ballistic arc against the destination.
 * State 0 initializes the bounds; later calls bisect the chosen quadrant. */
s32 Nav_RefineBallisticAim(AiController *actor) {
    CVector3 current;
    CVector3 delta;
    s32 first, last;
    s32 keyCount;
    LevelActor *instance;
    LevelActor *activeInstance;
    f32 angleCosineSquared;
    f32 horizontalDistance;
    f32 heightDelta;
    f32 scale;
    f32 deltaX;
    f32 lateral;
    f32 angleCosine;
    f32 deltaZ;
    f32 trajectoryHeight;
    f32 initialHeightDelta;
    f32 currentDeltaZ;
    f32 fallbackPitch;
    f32 initialDeltaX;
    f32 currentDeltaY;
    f32 secondaryPitch;
    s32 trajectoryMode;
    s32 *ballisticResource;
    s32 obstructedQuadrant;
    s32 iterationState;
    s32 nextIteration;
    s32 initialQuadrant;
    s32 secondaryQuadrant;
    s32 fallbackQuadrant;
    BallisticResourceKeys *resourceKeys;
    u32 resourceKey;
    EffectEntry *parameterRecord;
    BallisticParams *speedParameters;
    BallisticParams *gravityParameters;

    trajectoryMode = ((SharedPlayer *)actor->player)->selectedWeapon;
#line 65
    resourceKey = 0;
    if (trajectoryMode != actor->trajectoryMode) {
        actor->trajectoryInitialized = 0;
        actor->trajectoryMode = (s32) trajectoryMode;
    }
    if (actor != 0) {
        iterationState = actor->trajectoryInitialized;
        if (iterationState == 0) {
            instance = ((LevelActor *)actor->player);
#line 74
            current = instance->position0;
            delta = actor->targetPosition;
            initialDeltaX = delta.x - current.x;
            initialHeightDelta = delta.y - current.y;
            deltaZ = delta.z - current.z;
            delta.x = initialDeltaX;
            delta.y = initialHeightDelta;
            delta.z = deltaZ;
            actor->distance = sqrtf((initialDeltaX * initialDeltaX) + (initialHeightDelta * initialHeightDelta) + (deltaZ * deltaZ));
            heightDelta = delta.y;
            delta.y = 0;
            horizontalDistance = sqrtf((delta.x * delta.x) + (delta.z * delta.z));
            {
                switch (trajectoryMode) {
                case 10:
                case 12:
                    actor->trajectoryInitialized = 1;
                    actor->trajectoryPending = 1;
                    actor->trajectoryComplete = 0;
                    break;
                case 6:
                case 8:
                    actor->trajectoryInitialized = 11;
                    actor->trajectoryPending = 0;
                    actor->trajectoryComplete = 1;
                    break;
                case 9:
                    actor->trajectoryInitialized = 1;
                    actor->trajectoryPending = 1;
                    actor->trajectoryComplete = 1;
                    break;
                default:
                case 7:
                case 11:
                if (horizontalDistance == 0.0f) {
                    if (heightDelta < 0.0f) {
                        actor->initialPitch = (f32) -90.0f;
                    } else {
                        actor->initialPitch = (f32) 90.0f;
                    }
                } else {
                    actor->initialPitch = (f32) (atan2f(heightDelta, horizontalDistance) * 57.2957764f);
                }
                actor->trajectoryPending = 0;
                actor->trajectoryComplete = 0;
                actor->previousPitch = actor->initialPitch;
                actor->previousPitchDelta = actor->pitchDelta = 0.0f;
                return 1;
                }
                    if (horizontalDistance == 0.0f) {
                        if (heightDelta < 0.0f) {
                            actor->targetPitch = -90.0f;
                        } else {
                            actor->targetPitch = 90.0f;
                        }
                    } else {
                        actor->targetPitch = atan2f(heightDelta, horizontalDistance) * 57.2957764f;
                    }
                    actor->previousPitch = actor->targetPitch;
                    if (45.0f < actor->targetPitch) {
                        actor->pitchSearchStep = 0;
                    } else {
                        initialQuadrant = 1;
                        if (!(actor->targetPitch > 0.0f)) {
                            initialQuadrant = 2;
                            if (!(-45.0f < actor->targetPitch)) {
                                initialQuadrant = 3;
                            }
                        }
                        actor->pitchSearchStep = initialQuadrant;
                    }
                    actor->upperPitchBound = 90.0f - ((f32) actor->pitchSearchStep * 45.0f);
                    actor->lowerPitchBound = actor->targetPitch;
                    actor->targetPitch = (actor->upperPitchBound + actor->lowerPitchBound) * 0.5f;
                    if (actor->trajectoryPending != 0) {
                        actor->previousPitch = actor->targetPitch;
                    }
                    return 0;
            }
        } else {
            if (iterationState < 11) {
                if (trajectoryMode == 2 || trajectoryMode == 9 || trajectoryMode == 10 || trajectoryMode == 12) {
                    resourceKey = 302;
                }
            } else if (iterationState < 21) {
                actor->trajectoryPending = 0;
                if (trajectoryMode == 6 || trajectoryMode == 8 || trajectoryMode == 9) {
                    resourceKey = 302;
                }
            } else {
                goto block_88;
            }
            {
                if (actor->trajectoryInitialized < 21) {
                    ballisticResource = (s32 *)(g_world.batchSlotPool.resource);
                    resourceKeys = (void *)GetPackSection(ballisticResource, 1);
                    keyCount = resourceKeys->count;
                    if (Defs_FindSortedGroupRange(resourceKeys->keys, keyCount, resourceKey, &first, &last) == 0) {
                        actor->trajectoryPending = 0;
                        actor->trajectoryComplete = 0;
                        actor->trajectoryInitialized = 0;
                        return 1;
                    }
                    {
                        BallisticResourceRecords *records = (void *)GetPackSection(ballisticResource, 2);
                        parameterRecord = records->records;
                        parameterRecord += first;
                    }
                    speedParameters = ((BallisticParams *)(Effect_PackRef(ballisticResource, parameterRecord->physicsRef)));
                    scale = Rumble_SamplePackedFloatRange((s32)(((u32)speedParameters->speedHi << 16U) | (u32)speedParameters->speedLo));
                    gravityParameters = ((BallisticParams *)(Effect_PackRef(ballisticResource, parameterRecord->physicsRef)));
#line 191
                    lateral = Rumble_SamplePackedFloatRange((s32)(((u32)gravityParameters->gravityHi << 16U) | (u32)gravityParameters->gravityLo));
                    activeInstance = ((LevelActor *)actor->player);
#line 193
                    current = activeInstance->position0;
                    delta = actor->targetPosition;
                    deltaX = delta.x - current.x;
                    currentDeltaY = delta.y - current.y;
                    currentDeltaZ = delta.z - current.z;
                    delta.x = deltaX;
                    delta.y = currentDeltaY;
                    delta.z = currentDeltaZ;
                    actor->distance = sqrtf((deltaX * deltaX) + (currentDeltaY * currentDeltaY) + (currentDeltaZ * currentDeltaZ));
                    heightDelta = delta.y;
                    delta.y = 0;
                    horizontalDistance = sqrtf((delta.x * delta.x) + (delta.z * delta.z));
                    angleCosine = cosf(actor->targetPitch * 0.0174532942f);
                    angleCosineSquared = angleCosine * angleCosine;
                    trajectoryHeight = (tanf(actor->targetPitch * 0.0174532942f) * horizontalDistance) + ((lateral * (horizontalDistance * horizontalDistance)) / (2.0f * (scale * scale) * angleCosineSquared));
                    if (((heightDelta - 1.0f) <= trajectoryHeight) && (trajectoryHeight <= (heightDelta + 1.0f))) {
                        if (Nav_IsBallisticArcObstructed(actor, scale, lateral) != 0) {
                            obstructedQuadrant = actor->pitchSearchStep;
                            if (obstructedQuadrant > 0) {
                                actor->pitchSearchStep--;
                                actor->upperPitchBound = (f32) (90.0f - ((f32) actor->pitchSearchStep * 45.0f));
                                actor->lowerPitchBound = (f32) (45.0f - ((f32) actor->pitchSearchStep * 45.0f));
                                if (actor->trajectoryPending != 0) {
                                    actor->trajectoryInitialized = 1;
                                } else {
                                    actor->trajectoryInitialized = 11;
                                }
                                return 0;
                            }
                        }
                        if ((actor->trajectoryPending != 0) && (actor->trajectoryComplete != 0)) {
                            actor->trajectoryInitialized = 11;
                            actor->trajectoryPending = 0;
                            actor->pitchDelta = (f32) (actor->targetPitch - actor->initialPitch);
                            secondaryPitch = actor->previousPitch;
                            if (45.0f < secondaryPitch) {
                                actor->pitchSearchStep = 0;
                            } else {
                                secondaryQuadrant = 1;
                                if (!(secondaryPitch > 0.0f)) {
                                    secondaryQuadrant = 2;
                                    if (!(-45.0f < secondaryPitch)) {
                                        secondaryQuadrant = 3;
                                    }
                                }
                                actor->pitchSearchStep = secondaryQuadrant;
                            }
                            actor->upperPitchBound = (f32) (90.0f - ((f32) actor->pitchSearchStep * 45.0f));
                            actor->lowerPitchBound = (f32) (45.0f - ((f32) actor->pitchSearchStep * 45.0f));
                            return 0;
                        }
                        actor->trajectoryPending = 0;
                        actor->trajectoryComplete = 0;
                        actor->trajectoryInitialized = (s32) (actor->trajectoryInitialized + 1);
                        actor->pitchDelta = (f32) (actor->targetPitch - actor->initialPitch);
                        return 1;
                    }
                    nextIteration = actor->trajectoryInitialized + 1;
                    if (nextIteration == 11) {
                        fallbackPitch = actor->previousPitch;
                        actor->trajectoryPending = 0;
                        actor->trajectoryInitialized = (s32) (actor->trajectoryInitialized + 1);
                        actor->pitchDelta = (f32) (actor->targetPitch - actor->initialPitch);
                        if (45.0f < fallbackPitch) {
                            actor->pitchSearchStep = 0;
                        } else {
                            fallbackQuadrant = 1;
                            if (!(fallbackPitch > 0.0f)) {
                                fallbackQuadrant = 2;
                                if (!(-45.0f < fallbackPitch)) {
                                    fallbackQuadrant = 3;
                                }
                            }
                            actor->pitchSearchStep = fallbackQuadrant;
                        }
                        actor->upperPitchBound = (f32) (90.0f - ((f32) actor->pitchSearchStep * 45.0f));
                        actor->lowerPitchBound = (f32) (45.0f - ((f32) actor->pitchSearchStep * 45.0f));
                        if (actor->trajectoryComplete == 0) {
                            actor->trajectoryInitialized = 0;
                        }
                        return actor->trajectoryComplete == 0;
                    }
                    if (nextIteration >= 21) {
                        actor->trajectoryPending = 0;
                        actor->trajectoryComplete = 0;
                        actor->trajectoryInitialized = (s32) (actor->trajectoryInitialized + 1);
                        actor->previousPitchDelta = (f32) (actor->targetPitch - actor->previousPitch);
                        return 1;
                    }
                    if (actor->pitchSearchStep >= 0 && actor->pitchSearchStep <= 3) {
                        /* A short arc raises the low bound, except in the steepest quadrant, where it lowers the high one. */
                        if ((trajectoryHeight < (heightDelta - 1.0f)) == (actor->pitchSearchStep == 0)) {
                            actor->upperPitchBound = actor->targetPitch;
                        } else {
                            actor->lowerPitchBound = actor->targetPitch;
                        }
                    }
                    actor->trajectoryInitialized = (s32) (actor->trajectoryInitialized + 1);
                    actor->targetPitch = (actor->upperPitchBound + actor->lowerPitchBound) * 0.5f;
                    return 0;
                }
                goto block_88;
            }
block_88:
            actor->trajectoryInitialized = 0;
            actor->trajectoryPending = 0;
            actor->trajectoryComplete = 0;
            /* Duplicate return node #89. Try simplifying control flow for better match */
            return 1;
        }
    } else {
        return 1;
    }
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
#line 334
    delta.x *= scale * cosf(actor->targetPitch);
    delta.z = (actor->targetPosition.z - ((LevelActor *)actor->player)->position0.z) * invDuration;
#line 336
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
#line 354
    accelScale = segment * segment * g_ballisticAccelerationScale;
    accelX = acceleration.x * accelScale;
    accelY = acceleration.y * accelScale;
    accelZ = acceleration.z * accelScale;

    desired.x = current.x + delta.x * segment + accelX;
    desired.y = current.y + delta.y * segment + accelY;
    desired.z = current.z + delta.z * segment + accelZ;

    elapsed = segment;

    if (CCollision_SweepPoint(actor->player, current, desired, &g_particleCollisionProbeResult) != 0 &&
#line 366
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
#line 383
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
