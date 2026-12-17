#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS_H
#define MENU_SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJB.H"
#include "COMMON/PACKED.H"
#include "COMMON/SHAREDPLAYER.H"
/* The resource header is followed by count input records or runtime actors. */
typedef struct LevelBlock {
    s32 size;
    s32 count;
    LevelActor objects[1];
} LevelBlock;
struct ItemsPendingState {
    char p[4544];
    s32 firstPendingCount;
    s32 secondPendingCount;
    char q[8];
    s32 firstPendingEntries;
    s32 secondPendingEntries;
};
struct SceneLightLoadView {
    char pad0[0x1B2B0];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr light;
#else
#line 25
    struct CROMLevel_t *light;
#endif
#line 26
    s16 dir[3];
};
struct MenuPlayerPoolView {
    s32 actorHandle;
    char pad0[0x4 - 0x0 - sizeof(s32)];
    s32 actors;
    char pad4[0x8 - 0x4 - sizeof(s32)];
    s32 actorCount;
    char pad8[0xC - 0x8 - sizeof(s32)];
    IntrusiveList active;
    IntrusiveList available;
    char pad34[0x38 - 0x34];
    s32 reservedWord15;
    char pad38[0x40 - 0x38 - sizeof(s32)];
    char cameraStorage;
    char pad40[0xF18 - 0x40 - sizeof(char)];
    s32 reservedWord16;
    char padF18[0xF1C - 0xF18 - sizeof(s32)];
    s32 reservedWord17;
    char padF1C[0xF20 - 0xF1C - sizeof(s32)];
    s32 reservedWord18;
    char padF20[0xF24 - 0xF20 - sizeof(s32)];
    IntrusiveList auxiliaryEntries;
    char padF24[0x1200 - 0xF24 - sizeof(IntrusiveList)];
    s32 reservedWord19;
};
struct SceneGridCellLoadView {
    char pad0[0x30];
    s32 key;
    char pad34[0x64 - 0x34];
    s32 file;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr grid;
#else
#line 57
    void *grid;
#endif
#line 58
};
struct Node_Items_FindPlacedObjectsByKey {
    s32 index;
    s32 link[2];
};
struct SceneResourceOwnerView {
    char pad0[0xB8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle1;
#else
#line 65
    void * sceneResourceHandle1;
#endif
#line 66
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle2;
#else
#line 66
    void * sceneResourceHandle2;
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle3;
#else
#line 67
    void * sceneResourceHandle3;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle4;
#else
#line 68
    void * sceneResourceHandle4;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle5;
#else
#line 69
    void * sceneResourceHandle5;
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle6;
#else
#line 70
    void * sceneResourceHandle6;
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle7;
#else
#line 71
    void * sceneResourceHandle7;
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle8;
#else
#line 72
    void * sceneResourceHandle8;
#endif
#line 73
    char padD4[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle9;
#else
#line 74
    void * sceneResourceHandle9;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle10;
#else
#line 75
    void * sceneResourceHandle10;
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstOptionalResource;
#else
#line 76
    void * firstOptionalResource;
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr secondOptionalResource;
#else
#line 77
    void * secondOptionalResource;
#endif
#line 78
    char padF4[0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thirdOptionalResource;
#else
#line 79
    void * thirdOptionalResource;
#endif
#line 80
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sceneResourceHandle11;
#else
#line 80
    void * sceneResourceHandle11;
#endif
#line 81
    char pad100[0x1B3FC];
    IntrusiveList allocations;
};
struct ItemsPreviewStateB {
    char pad[0x3C];
    int resource;
    char pad40[8];
    int bank;
    char pad4c[0x1B3C0];
    int selection;
    char pad1b410[12];
    int changed;
};
struct ObjA {
    s8 pad0;
    s8 type;
    char pad2[0x20 - 2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr block;
#else
#line 98
    void **block;
#endif
#line 99
    char pad24[0xE8 - 0x24];
};
struct ItemsSelectionState {
    char pad[0x1B2B0];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr input;
#else
#line 103
    ResourceSmpFlickerCreateFlickerWidget *input;
#endif
#line 104
    char pad1b2b4[0x15C];
    int mode;
    int active;
    char pad1b418[0x20];
    int selection;
};
struct MenuEntryPoolCountView {
    struct MenuEntryPoolEntry entries[4];
    IntrusiveList free;
    IntrusiveList active;
    s16 count;
};
typedef struct CollisionBuildHeader {
    s32 count;
    s32 offsets[5];
} CollisionBuildHeader;
typedef struct CollisionBuildList {
    s32 kind;
    s32 count;
    CollisionBuildFace items[0];
} CollisionBuildList;
typedef union CollisionBuildMeshHandle {
    struct CacheResourceBlockView canonical;
#if __SIZEOF_POINTER__ > 4
    struct { N64cGuestPtr data; s32 size,refs,flags; } payload;
#else
#line 125
    struct { void *data; s32 size,refs,flags; } payload;
#endif
#line 126
} CollisionBuildMeshHandle;
typedef struct CollisionBuildVertexList { s32 kind,count; CollisionBuildVertex items[0]; } CollisionBuildVertexList;
typedef struct CollisionBuildTriangleList { s32 kind,count; CollisionBuildTriangle items[0]; } CollisionBuildTriangleList;
typedef struct CollisionBuildWorld {
    char pad0[0x84];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tree;
#else
#line 133
    int *tree;
#endif
#line 134
    char pad88[0x1B2FC - 0x88];
    f32 minY;
    char pad1B300[0x1B40C - 0x1B300];
    s32 group;
} CollisionBuildWorld;
struct SceneLoadResourcesView {
    s32 reservedWord;
    s32 reservedWord1;
    s32 reservedWord2;
    s32 bloodlustDirectoryKey;
    s32 bloodlustDirectorySize;
    s32 reservedWord3;
    s32 reservedWord4;
    s32 levelDirectoryKey;
    s32 textureDirectoryKey;
    s32 objectDirectoryKey;
    s32 binaryDirectoryKey;
    s32 graphicsetDirectoryKey;
    char pad30[4];
    s32 sectionEighteenKey;
    s32 sectionSixAddress;
    s32 sectionSevenAddress;
    char pad40[4];
    s32 sectionSixSize;
    s32 sectionSevenSize;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr levelDirectoryHandle;
#else
#line 159
    void *levelDirectoryHandle;
#endif
#line 160
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr textureDirectoryHandle;
#else
#line 160
    void *textureDirectoryHandle;
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr objectDirectoryHandle;
#else
#line 161
    void *objectDirectoryHandle;
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr binaryDirectoryHandle;
#else
#line 162
    void *binaryDirectoryHandle;
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr graphicsetDirectoryHandle;
#else
#line 163
    void *graphicsetDirectoryHandle;
#endif
#line 164
    char pad60[16];
    s32 particleSwooshes;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cinemaDirectoryHandle;
#else
#line 166
    void *cinemaDirectoryHandle;
#endif
#line 167
    s32 geometry;
    char pad7C[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr placedActorStorage;
#else
#line 169
    void *placedActorStorage;
#endif
#line 170
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr collisionStorage;
#else
#line 170
    void *collisionStorage;
#endif
#line 171
    s32 reservedWord5;
    char pad8C[4];
    s32 warpDestinations;
    s32 objectTypes;
    s32 sectionTenObjectTypes;
    s32 graphicsetTypes;
    s32 sectionTwelveData;
    s32 curves;
    s32 sectionFifteenData;
    s32 rumbleLabels;
    s32 linkGroupTypes;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr particleEffectHandle;
#else
#line 182
    void *particleEffectHandle;
#endif
#line 183
    char padB8[56];
    s32 reservedWord6;
    s32 reservedWord7;
    s32 reservedWord8;
    s32 reservedWord9;
    char pad100[12];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr warpDestinationsHandle;
#else
#line 189
    void *warpDestinationsHandle;
#endif
#line 190
    char pad110[16];
    s32 reservedWord10;
    s32 reservedWord11;
    char pad128[111072];
    s32 reservedWord12;
    char pad1B30C[16];
    s32 reservedWord13;
    char pad1B320[236];
    s32 visibilityGroup;
    char pad1B410[0x40];
    struct { u32 words[7]; } simpleModelHeaders[5]; /* 0x1B450 */
    char pad1B4DC[0x1B614 - 0x1B4DC];
    s32 spawnOffsetX;
    s32 spawnOffsetY;
    s32 spawnOffsetZ;
    char pad1B620[64];
    s32 reservedWord14;
    char pad1B664[64];
    s32 selectedActorCount;
    char pad1B6A8[4];
    s32 sceneLoadResetState;
};
struct ItemsPreviewStateA {
    char pad0[4];
    s32 loaded;
    char pad8[48];
    s32 directoryKey;
    char pad3C[8];
    s32 resourceFlags;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
