#include "PORT/PTR_OPS.H"
#line 1
#ifndef ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#define ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#include "TYPES.H"
#include <stddef.h>
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/COLORENTRY.H"
struct ObjectCSceneStartEventClips {
    char pad[0xA8];
    void *clipGroupKeys;
#line 9
    void *clipDefinitions;
#line 10
};
struct Container {
    char pad0[0x138];
    void *actors;
#line 14
    s32 actorCursor;
    s32 actorCount;
};

struct SceneActiveResourceCountView {
    char pad0[0x10BC];
    int activeResourceCount;
};

typedef struct AnimationPoseFrameSet {
    s32 stride;
    s32 count;
    AnimationPoseFrame frames[1];
} AnimationPoseFrameSet;
/* Frame = 0x38 bytes (CVector3 position + poseData[0x38 - 12]). Header = stride + count = 8, so sizeof = 8 + 0x38 = 0x40. */
_Static_assert(sizeof(AnimationPoseFrame) == 0x38, "animation pose frame set record");
_Static_assert(offsetof(AnimationPoseFrameSet, frames) == 8, "animation pose frame set record");
_Static_assert(sizeof(AnimationPoseFrameSet) == 0x40, "animation pose frame set record");
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
