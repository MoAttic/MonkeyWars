#include "PORT/PTR_OPS.H"
#line 1
#ifndef SCENE_SHAREDRECAT16E0V3_H
#define SCENE_SHAREDRECAT16E0V3_H
#include "TYPES.H"

typedef struct ScenePlayerNavigationLinkView ScenePlayerNavigationLinkView;
struct ScenePlayerNavigationLinkView {
    char pad0[0x8];
    u8 address8; /* +0x8: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad9[0x144B];
    void *navigationRecord;
#line 11
    char pad1458[0x288];
    void *nextPlayer;
#line 13
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
