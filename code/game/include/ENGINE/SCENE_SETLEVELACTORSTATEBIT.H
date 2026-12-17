#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#define ENGINE_SCENE_SETLEVELACTORSTATEBIT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/COLORENTRY.H"
struct ObjectCSceneStartEventClips {
    char pad[0xA8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr clipGroupKeys;
#else
#line 8
    struct StridedTable *clipGroupKeys;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr clipDefinitions;
#else
#line 9
    struct StridedTable *clipDefinitions;
#endif
#line 10
};
struct Container {
    char pad0[0x138];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actors;
#else
#line 13
    struct SceneActorMatchRecord *actors;
#endif
#line 14
    s32 actorCursor;
    s32 actorCount;
};
struct ScenePackSectionTableView {
    char pad0[0x78];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sectionTable;
#else
#line 19
    void * sectionTable;
#endif
#line 20
};
struct SceneActiveResourceCountView {
    char pad0[0x10BC];
    int activeResourceCount;
};
struct SceneNestedPackSectionTableView {
    char pad0[0x7C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr nestedSectionTable;
#else
#line 27
    void * nestedSectionTable;
#endif
#line 28
};
struct OwnerSceneUnlockActiveSectionResources {
    char pad0[0x944];
    s32 reservedWord944;
    char pad948[0xC4C - 0x948];
    s32 reservedWordC4C;
    char padC50[0x10BC - 0xC50];
    s32 activeResourceCount;
    char pad10C0[0x1500 - 0x10C0];
    s32 prevCount;
    s32 count;
    Triple entries[1];
};
typedef struct AnimationPoseFrameSet {
    s32 stride;
    s32 count;
    AnimationPoseFrame frames[1];
} AnimationPoseFrameSet;
struct Field_void_80 {
    char pad[0x80];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value;
#else
#line 48
    void * value;
#endif
#line 49
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ENGINE_SCENE_SETLEVELACTORSTATEBIT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ENGINE_SCENE_SETLEVELACTORSTATEBIT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
