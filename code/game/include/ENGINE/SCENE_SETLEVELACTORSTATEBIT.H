#include "PORT/PTR_OPS.H"
#line 1
#ifndef ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#define ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#include "TYPES.H"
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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
