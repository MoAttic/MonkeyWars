#ifndef SCENE_SCENEGLOBAL_H
#define SCENE_SCENEGLOBAL_H
#include "TYPES.H"

typedef struct Shared_SceneGlobal Shared_SceneGlobal;
struct Shared_SceneGlobal {
    u8 pad0[72]; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
    u8 address48; /* +0x48: src/Scene_LoadLevelResources_SceneResourceState.c */
};
typedef char Shared_SceneGlobal_size_check[(sizeof(Shared_SceneGlobal) == 0x49) ? 1 : -1];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEGLOBAL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_SCENE_SCENEGLOBAL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
