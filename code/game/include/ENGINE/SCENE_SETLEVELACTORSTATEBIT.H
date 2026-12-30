#include "PORT/PTR_OPS.H"
#line 1
#ifndef ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#define ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#include "TYPES.H"
#include <stddef.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/COLORENTRY.H"
typedef struct AnimationPoseFrameSet {
    s32 stride;
    s32 count;
    AnimationPoseFrame frames[];
} AnimationPoseFrameSet;
/* Frame = 0x38 bytes (CVector3 position + poseData[0x38 - 12]). Header = stride + count = 8. */
_Static_assert(sizeof(AnimationPoseFrame) == 0x38, "animation pose frame set record");
_Static_assert(offsetof(AnimationPoseFrameSet, frames) == 8, "animation pose frame set record");
_Static_assert(sizeof(AnimationPoseFrameSet) == 8, "animation pose frame set record");
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/WORLD.H"
void Scene_DecrementTriggerCounter(void *world, s32 triggerIndex);
void *Scene_RequestBinaryResourceByKey(Shared_World *world, s32 resourceId, s32 mode, s32 direct);
void Scene_SetRecordBitForLevel(Shared_World *worldState, s32 index, s32 recordBitIndex, s32 enabled);
void Scene_SetTriggerBitForLevel(Shared_World *worldState, s32 index, s32 triggerBitIndex, s32 enabled);
void Scene_SetTriggerStateBit(void *world, void *trigger, s32 triggerIndex);
void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra);
s32 Scene_TestTriggerCounterZero(void *world, s32 triggerIndex);
s32 Scene_TestTriggerStateBit(Shared_World *world, void *trigger);
#endif
