#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/MANAGER.H"
#include "TYPES.H"
#include "SCENE/CACHE_ALLOCATEMEMORY.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/AIPROFILE.H"
#include "include_asm.h"
#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/RESULTS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "ENGINE/ANIM/GASTATE/GOBJINST_BUILDACTORPOSE_DATA.H"

/* GASTATE_3.CPP */
/** Initialize the compact record fields written by the VRAM 0x802624A0 leaf. */
void Gastate_ResetAnimationReference(void *record) {
    struct Anim *anim = record;
    anim->current = -1;
    anim->next = 0;
    anim->time = 0;
    anim->frames = 0;
    anim->blending = 0;
    anim->active = 1;
    anim->resource = 0;
}

void Gastate_ReleaseAnimationResource(void *animationState) {
    Cache_UnlockResource(0, ((struct CacheResourceNode *)(((struct Anim *)animationState)->resource)));
#line 31
    ((struct Anim *)animationState)->resource = 0;
}

s32 Gastate_IsAnimationResourceRetained(void *animationState) {
    struct Anim *animationRecord = animationState;
    void *animationResourceHandle = ((void *)(animationRecord->resource));
#line 37
    if (animationResourceHandle == 0) {
        return 0;
    }
    return Cache_IsResourceRetained(animationResourceHandle) != 0;
}

void Gastate_CopyAnimationSectionSix(void *animationState, Six *recordOut) {
    Six *result = (Six *)GetPackSection((void *)Polytrak2_GetResidentResource(animationState), 6);

    *recordOut = *result;
}

/* GASTATE_4.CPP */
char *Gastate_GetAnimationPoseSection(void *animationState) {
    return GetPackSection(GetPackSection(Polytrak2_GetResidentResource(animationState), 3), 0);
}

void *Gastate_GetAnimationEventEntries(void *animationState) {
    return (u8 *)GetPackSection(Polytrak2_GetResidentResource(animationState), 4) + 8;
}
#line 57

s32 Gastate_GetAnimationEventCount(void *animationState) {
    return ((s32 *)GetPackSection(Polytrak2_GetResidentResource(animationState), 4))[1];
}

/* GASTATE_5.CPP */
extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);


s32 Gastate_RequestAnimationResource(void *animationState, void *resourceTable, s32 resourceGroup, s32 animationId) {
    struct Anim *out = animationState;
    void *resource;
    ResourceEntry *entry;
    u16 value;
    s32 key;
    s32 resourceBytes;

    if (animationId == -1) {
        ((out->resource) = (void *)(0));
#line 99
        return 0;
    }

    key = LocatePackSection(resourceTable, resourceGroup, animationId, &resourceBytes);
    resource = Cache_RequestResource(0, (u32)key, (u32)key, (u32)resourceBytes, 4, (uintptr_t)animationState,
#line 104
                            (void *)&Polytrak2_RebuildExpandedAnimationResource, g_animationText, 0);
    ((out->resource) = (resource));
#line 106
    if (!Gastate_IsAnimationResourceRetained(animationState)) {
        return 0;
    }

    resource = Polytrak2_GetResidentResource(animationState);
    entry = GetPackSection(resource, 0);
    value = entry->count;
    out->current = (s16)animationId;
    out->frames = value;
    resource = GetPackSection(resource, 3);
    out->length = ((ResourceEntry *)GetPackSection(resource, 0))->span;
    return 1;
}

#if defined(VERSION_US)
unsigned int k_GobjinstBuildactorposeEncodedWords[3] = {
    0x5F4D3230, 0x01000096, 0x08000800,
};
#endif
