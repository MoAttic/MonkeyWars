#include <math.h>

#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/MTX.H"
#include "TYPES.H"
#include "ENGINE/INSTANCE/GASTATE_ADVANCEROOTMOTION_DATA.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "ENGINE/ANIM/GASTATE/GASTATE.H"

/* Switches an animation track to its pending clip when asked and the clip differs: keeps a copy of the track, loads the pending clip's resource and, when it is ready, reads its frame count and length, hands the old state to the previous track slot, restarts the track on the new clip and reports the switch; otherwise, or when not switching, it reloads the current clip and reports no switch. */

extern s32 LocatePackSection(void *, s32, s32, s32 *);


extern s32 Gastate_IsAnimationResourceRetained(Anim *);


static inline s32 load(Anim *anim, uintptr_t table, s32 key, s32 id) {
    s32 size;
    s32 clip;
    void *header;

    if (id == -1) {
        ((anim->resource) = (void *)(0));
#line 37
        return 0;
    }
    clip = LocatePackSection(((void *)(table)), key, id, &size);
    ((anim->resource) = (Cache_RequestResource(0, (u32)clip, (u32)clip, (u32)size, 4, (uintptr_t)anim, (void *)&Polytrak2_RebuildExpandedAnimationResource, g_animationText, 0)));
#line 41
    if (Gastate_IsAnimationResourceRetained(anim) == 0) {
        return 0;
    }
    header = Polytrak2_GetResidentResource(anim);
    anim->frames = ((u16 *)GetPackSection(header, 0))[3];
    anim->current = (s16)id;
    anim->length = ((u16 *)GetPackSection(GetPackSection(header, 3), 0))[1];
    return 1;
}

extern void Polytrak2_SampleVectorTrack(void *,s32,f32,CVector3 *);

extern f32 g_rootMotionAngleScale;

extern f32 g_rootMotionFrameAdvanceScale;

extern f32 g_rootMotionWrappedAngleScale;

extern f32 g_rootMotionCurrentAngleScale;

/** Samples the root heading of a clip at a play position, kept inside the clip's angle keys. */
static f32 root_angle(Anim *anim, f32 position, f32 scale) {
    const s16 *keys = ((AngleKeys *)GetPackSection(Polytrak2_GetResidentResource(anim), 0))->keys;
    const s32 last = anim->frames - 1;
    const f32 inside = fminf(fmaxf(position, 0.0f), (f32)last);
    const s32 first = (s32)inside;
    const s32 next = first + 1 < last ? first + 1 : last;

    return Graphu64_InterpolateWrappedValue(inside - (f32)first, (f32)keys[first] * scale, (f32)keys[next] * scale);
}

void Gastate_SwitchRequestedAnimation(Anim *anim, uintptr_t table, s32 key, s32 blend, s32 *switched, Anim *previous) {
    s32 current;
    s32 next;
    Anim saved;

    current = anim->current;
    next = anim->next;
    if (next != current && blend != 0) {
        anim->active = 1;
        saved = *anim;
        if (load(anim, table, key, next)) {
            if (previous != 0) {
                *previous = saved;
                previous->current = (s16)current;
                previous->next = (s16)current;
                previous->active = 1;
            }
            anim->current = (s16)next;
            anim->next = (s16)next;
            anim->time = 0;
            anim->blending = 0;
            anim->active = 1;
            if (switched != 0) {
                *switched = 1;
            }
            return;
        }
        if (switched != 0) {
            *switched = 0;
        }
        load(anim, table, key, current);
        return;
    }
    if (switched != 0) {
        *switched = 0;
    }
    load(anim, table, key, current);
}

void Gastate_AdvanceRootMotion(Anim *animationChannel, CVector3 *translationDeltaOut, f32 *angleDeltaOut, LevelActor *rootMotionActor, f32 frameStep) {
    CVector3 startRootPosition;
    CVector3 endRootPosition;
    f32 startRootAngle;
    f32 lastFramePosition;
    f32 previousFramePosition;
    f32 advancedFramePosition;
    f32 restartPosition;
    RootClip *rootMotionClip;
    s32 restartFrame;
    s32 lastFrameIndex;
    void *header;

    header = Polytrak2_GetResidentResource(animationChannel);
    translationDeltaOut->x = 0.0f;
    translationDeltaOut->y = 0.0f;
    translationDeltaOut->z = 0.0f;
    *angleDeltaOut = 0.0f;
    /* A clip of no frames has no root to move. */
    if (animationChannel->frames == 0) {
        animationChannel->time = 0.0f;
        return;
    }
    lastFrameIndex = animationChannel->frames - 1;
    lastFramePosition = (f32)lastFrameIndex;
    /* A play position that is no number would stay one for good. */
    if (!isfinite(animationChannel->time) || animationChannel->time < 0.0f) {
        animationChannel->time = 0.0f;
    }
    if (((u32)rootMotionActor->flags & 0x08000000U) != 0U) {
        animationChannel->time = lastFramePosition;
        Gobjinst_DispatchAnimationIntervalEvents((char *)rootMotionActor, animationChannel, 0.0f, lastFramePosition);
        rootMotionActor->flags = (s32)((u32)rootMotionActor->flags & ~0x08000000U);
    }
    rootMotionClip = GetPackSection(header, 3);
    rootMotionClip = GetPackSection(rootMotionClip, 0);
    Polytrak2_SampleVectorTrack(animationChannel, 0, animationChannel->time, &startRootPosition);
    startRootAngle = root_angle(animationChannel, animationChannel->time, g_rootMotionAngleScale);
    previousFramePosition = animationChannel->time;
    advancedFramePosition =
        previousFramePosition + (frameStep * rootMotionClip->rate * g_rootMotionFrameAdvanceScale);
    if (isfinite(advancedFramePosition)) {
        animationChannel->time = advancedFramePosition;
    }
    Gobjinst_DispatchAnimationIntervalEvents((char *)rootMotionActor, animationChannel, previousFramePosition, animationChannel->time);
    if (lastFramePosition < animationChannel->time) {
        Polytrak2_SampleVectorTrack(animationChannel, 0, lastFramePosition, &endRootPosition);
        Graphu64_AddVec3(translationDeltaOut, translationDeltaOut, &endRootPosition);
        Graphu64_SubtractVectors(translationDeltaOut, translationDeltaOut, &startRootPosition);
        *angleDeltaOut += Graphu64_GetWrappedDifference(
            root_angle(animationChannel, lastFramePosition, g_rootMotionAngleScale), startRootAngle);
        restartFrame = rootMotionClip->loopStart != 0xFFFF ? rootMotionClip->loopStart : 0;
        if (restartFrame > lastFrameIndex) {
            restartFrame = lastFrameIndex;
        }
        restartPosition = (f32)restartFrame;
        animationChannel->time = (restartPosition + animationChannel->time) - lastFramePosition;
        if (lastFramePosition < animationChannel->time) {
            animationChannel->time = restartPosition;
        }
        if (restartFrame >= lastFrameIndex && animationChannel->current == animationChannel->next &&
            Gastate_GetAnimationEventCount(animationChannel) == 0) {
            animationChannel->active = 0;
        }
        Gobjinst_DispatchAnimationIntervalEvents((char *)rootMotionActor, animationChannel, restartPosition, animationChannel->time);
        Polytrak2_SampleVectorTrack(animationChannel, 0, restartPosition, &startRootPosition);
        startRootAngle = root_angle(animationChannel, restartPosition, g_rootMotionWrappedAngleScale);
        animationChannel->blending = 1;
    }
    Polytrak2_SampleVectorTrack(animationChannel, 0, animationChannel->time, &endRootPosition);
    Graphu64_AddVec3(translationDeltaOut, translationDeltaOut, &endRootPosition);
    Graphu64_SubtractVectors(translationDeltaOut, translationDeltaOut, &startRootPosition);
    *angleDeltaOut += Graphu64_GetWrappedDifference(
        root_angle(animationChannel, animationChannel->time, g_rootMotionCurrentAngleScale), startRootAngle);
}
