#include "PORT/STORAGE_VIEW.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MANAGER.H"
#include "TYPES.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/AIPROFILE.H"
#include "include_asm.h"
#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/RESULTS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"

/* GASTATE_3.CPP */
/** Initialize the compact record fields written by the VRAM 0x802624A0 leaf. */
void Gastate_ResetAnimationReference(void *record) {
    AnimationPoseRecordView *record_record = record;
    record_record->id = -1;
    record_record->frame = 0;
    record_record->reservedWord = 0;
    record_record->count = 0;
    record_record->flag0 = 0;
    record_record->flag1 = 1;
    record_record->data = 0;
}

void Gastate_ReleaseAnimationResource(void *animationState) {
#if __SIZEOF_POINTER__ > 4
    Cache_UnlockResource(0, GUEST_PTR((((struct AnimationResourceHandleView *) ((s8 *) animationState))->resourceHandle), struct CacheResourceNode *));
#else
#line 30
    Cache_UnlockResource(0, (struct CacheResourceNode *)(((struct AnimationResourceHandleView *) ((s8 *) animationState))->resourceHandle));
#endif
#line 31
    (((struct AnimationResourceHandleView *) ((s8 *) animationState))->resourceHandle) = 0;
}

s32 Gastate_IsAnimationResourceRetained(void *animationState) {
    ResourceHandleLinkView *animationRecord = animationState;
#if __SIZEOF_POINTER__ > 4
    void *animationResourceHandle = GUEST_GET(animationRecord->resourceHandle, void *);
#else
#line 36
    void *animationResourceHandle = animationRecord->resourceHandle;
#endif
#line 37
    if (animationResourceHandle == 0) {
        return 0;
    }
    return Cache_IsResourceRetained(animationResourceHandle) != 0;
}

void Gastate_CopyAnimationSectionSix(void *animationState, Six *recordOut) {
    Six *result = (Six *)SetN64_GetPackSection((void *)Polytrak2_GetResidentResource(animationState), 6);

    *recordOut = *result;
}

/* GASTATE_4.CPP */
char *Gastate_GetAnimationPoseSection(void *animationState) {
    return SetN64_GetPackSection(SetN64_GetPackSection(Polytrak2_GetResidentResource(animationState), 3), 0);
}

void *Gastate_GetAnimationEventEntries(void *animationState) {
    return SetN64_GetPackSection(Polytrak2_GetResidentResource(animationState), 4) + 8;
}
#line 57

s32 Gastate_GetAnimationEventCount(void *animationState) {
    return (((struct ResourceKeyView *) ((s8 *) SetN64_GetPackSection(Polytrak2_GetResidentResource(animationState), 4)))->key);
}

/* GASTATE_5.CPP */
extern s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

extern const char g_animationText[10];
#define g_animationText STORAGE_VIEW(g_animationText, ResourceEntry [])

void Gastate_InterpolateFrameAngles(AnimRef *animationState, f32 framePosition) {
    s16 *base;
    s32 count;
    s32 currentAngleFrame;
    s32 followingAngleFrame;
    s32 nextAngleFrame;
    f32 b_term;
    f32 e_term;

    base = (s16 *)((ResidentDataChunk *)SetN64_GetPackSection(Polytrak2_GetResidentResource(animationState), 0))->data;
    count = (s16)animationState->count;
    nextAngleFrame = count - 1;
    currentAngleFrame = (s32) framePosition;
    followingAngleFrame = currentAngleFrame + 1;
    if (followingAngleFrame < nextAngleFrame) {
        nextAngleFrame = followingAngleFrame;
    }
    b_term = (f32) base[currentAngleFrame] * g_animationFrameAngleScale;
    e_term = (f32) base[nextAngleFrame] * g_animationFrameAngleScale;
    Graphu64_InterpolateWrappedValue(framePosition - (f32) currentAngleFrame, b_term, e_term);
}

s32 Gastate_RequestAnimationResource(void *animationState, s32 resourceTable, s32 resourceGroup, s32 animationId) {
    AnimRef *out = animationState;
    void *resource;
    ResourceEntry *entry;
    u16 value;
    s32 key;
    s32 resourceBytes;

    if (animationId == -1) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(out->data, 0);
#else
#line 98
        out->data = 0;
#endif
#line 99
        return 0;
    }

    key = SetN64_LocatePackSection(GUEST_PTR(resourceTable, void *), resourceGroup, animationId, &resourceBytes);
#if __SIZEOF_POINTER__ > 4
    resource = Cache_RequestResource(0, key, key, resourceBytes, 4, GUEST_WORD(s32, animationState),
#else
#line 103
    resource = Cache_RequestResource(0, key, key, resourceBytes, 4, GUEST_WORD(int, animationState),
#endif
#line 104
                            &Gastate_AnimationResourceCallbackEntry, g_animationText, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(out->data, resource);
#else
#line 105
    out->data = resource;
#endif
#line 106
    if (!Gastate_IsAnimationResourceRetained(animationState)) {
        return 0;
    }

    resource = Polytrak2_GetResidentResource(animationState);
    entry = SetN64_GetPackSection(resource, 0);
    value = entry->count;
    out->id = animationId;
    out->count = value;
    resource = SetN64_GetPackSection(resource, 3);
    out->span = ((ResourceEntry *)SetN64_GetPackSection(resource, 0))->span;
    return 1;
}

#if defined(VERSION_US)
unsigned int k_GobjinstBuildactorposeEncodedWords[3] = {
    0x5F4D3230, 0x01000096, 0x08000800,
};
#endif
