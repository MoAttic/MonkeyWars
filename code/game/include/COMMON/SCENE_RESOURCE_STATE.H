#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SCENE_RESOURCE_STATE_H
#define COMMON_SCENE_RESOURCE_STATE_H
#include "TYPES.H"

typedef struct SceneResourceStateView SceneResourceStateView;
struct SceneResourceStateView {
    s32 loadStage; /* +0x0: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad4[0x18];
    s32 levelDirectoryKey; /* +0x1C: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad20[0x10];
    s32 sceneDirectoryKey; /* +0x30: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad34[0x8];
    u8 selectionClearCursorAnchor; /* +0x3C: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad3D[0x3];
    s32 visibilityResourceKey; /* +0x40: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad44[0x8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelDirectory;
#else
#line 17
    s32 * levelDirectory; /* +0x4C: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 18
    char pad50[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResources;
#else
#line 19
    s32 * sceneResources; /* +0x60: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 20
    u8 sceneIndexDataSlot; /* +0x64: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad65[0x3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gridBoundsAndSections;
#else
#line 22
    void * gridBoundsAndSections; /* +0x68: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 23
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr collisionData;
#else
#line 23
    void * collisionData; /* +0x6C: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 24
    char pad70[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr visibilityTable;
#else
#line 25
    s32 * visibilityTable; /* +0x8C: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 26
    char pad90[0x24];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slotPoolDefinition;
#else
#line 27
    s32 * slotPoolDefinition; /* +0xB4: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 28
    s32 levelIndexResourceHandle; /* +0xB8: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr collisionResourceHandle;
#else
#line 29
    void ** collisionResourceHandle; /* +0xBC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr gridBoundsResourceHandle;
#else
#line 30
    void ** gridBoundsResourceHandle; /* +0xC0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 31
    s32 sceneIndexResourceHandle; /* +0xC4: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelInfoResourceHandle;
#else
#line 32
    void ** levelInfoResourceHandle; /* +0xC8: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr skyLayersResourceHandle;
#else
#line 33
    void ** skyLayersResourceHandle; /* +0xCC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr animatedInstancesResourceHandle;
#else
#line 34
    void ** animatedInstancesResourceHandle; /* +0xD0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actorLinksResourceHandle;
#else
#line 35
    void ** actorLinksResourceHandle; /* +0xD4: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 36
    char padD8[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr matrixPoolResourceHandle;
#else
#line 37
    s32 * matrixPoolResourceHandle; /* +0xE8: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelPathsResourceHandle;
#else
#line 38
    void ** levelPathsResourceHandle; /* +0xEC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navPointsResourceHandle;
#else
#line 39
    void ** navPointsResourceHandle; /* +0xF0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navLinksResourceHandle;
#else
#line 40
    void ** navLinksResourceHandle; /* +0xF4: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 41
    char padF8[0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navVisionResourceHandle;
#else
#line 42
    void ** navVisionResourceHandle; /* +0xFC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 43
    s32 visibilityResourceHandle; /* +0x100: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad104[0x24];
    u8 matrixPool; /* +0x128: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad129[0xF];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelActors;
#else
#line 47
    void * levelActors; /* +0x138: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 48
    s32 levelActorCursor; /* +0x13C: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 levelActorCount; /* +0x140: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad144[0xF58 - 0x144];
    s32 kind1Cursor;
    char padF5C[0x1B08 - 0xF5C];
    u8 batchSlotPool; /* +0x1B08: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B09[0xFC6F];
    u8 effectPool; /* +0x11778: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad11779[0x3C0F];
    u8 sceneEffectPool; /* +0x15388: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad15389[0x5F27];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneSettings;
#else
#line 59
    void * sceneSettings; /* +0x1B2B0: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 60
    char pad1B2B4[0x8];
    u8 levelNameBuffer; /* +0x1B2BC: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B2BD[0x3F];
    f32 minimumCollisionY; /* +0x1B2FC: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr skyLayerEntries;
#else
#line 64
    void * skyLayerEntries; /* +0x1B300: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 65
    s32 skyLayerCount; /* +0x1B304: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B308[0x18];
    u8 dynamicLightPool; /* +0x1B320: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B321[0xE7];
    s32 specialSceneEnabled; /* +0x1B408: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 levelSelection; /* +0x1B40C: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B410[0xC];
    s32 gameplayStarted; /* +0x1B41C: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B420[0x14];
    s32 spawnPlacementKey; /* +0x1B434: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B438[0xA4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navPointSet;
#else
#line 76
    void * navPointSet; /* +0x1B4DC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 77
    s32 navPointCount; /* +0x1B4E0: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navLinkSet;
#else
#line 78
    void * navLinkSet; /* +0x1B4E4: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 79
    s32 navLinkCount; /* +0x1B4E8: src/Scene_LoadLevelResources_SceneResourceState.c */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr navVisionSet;
#else
#line 80
    void * navVisionSet; /* +0x1B4EC: src/Scene_LoadLevelResources_SceneResourceState.c */
#endif
#line 81
    s32 navVisionCount; /* +0x1B4F0: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B4F4[0xC];
    IntrusiveList navigationSearchNodes; /* +0x1B500: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B514[0x100];
    f32 spawnOffsetX;
    f32 spawnOffsetY;
    f32 spawnOffsetZ;
    char pad1B620[0x84];
    s32 selectedActorCount; /* +0x1B6A4: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B6A8[0x4];
    s32 sceneLoadResetState; /* +0x1B6AC: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B6B0[0x260];
    s32 visibilityHeaderWord0; /* +0x1B910: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 visibilityHeaderWord1; /* +0x1B914: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 visibilityHeaderWord2; /* +0x1B918: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 visibilityHeaderWord3; /* +0x1B91C: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 visibilityHeaderWord4; /* +0x1B920: src/Scene_LoadLevelResources_SceneResourceState.c */
    s32 visibilityHeaderWord5; /* +0x1B924: src/Scene_LoadLevelResources_SceneResourceState.c */
    char pad1B928[0x4];
    s32 hasVisibilityPayload; /* +0x1B92C: src/Scene_LoadLevelResources_SceneResourceState.c */
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SCENE_RESOURCE_STATE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SCENE_RESOURCE_STATE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
