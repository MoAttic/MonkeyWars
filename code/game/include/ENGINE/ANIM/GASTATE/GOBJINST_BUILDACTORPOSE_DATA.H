#ifndef ENGINE_ANIM_GASTATE_GOBJINST_BUILDACTORPOSE_DATA_H
#define ENGINE_ANIM_GASTATE_GOBJINST_BUILDACTORPOSE_DATA_H
#include "TYPES.H"
#include "COMMON/OBJRECAT5F14.H"

void Gastate_CopyAnimationSectionSix(void *animationState, Six *recordOut);
void *Gastate_GetAnimationEventEntries(void *animationState);
char *Gastate_GetAnimationPoseSection(void *animationState);
s32 Gastate_IsAnimationResourceRetained(void *animationState);
s32 Gastate_RequestAnimationResource(void *animationState, void *resourceTable, s32 resourceGroup, s32 animationId);
void Gastate_ResetAnimationReference(void *record);
#endif
