#include "PORT/PTR_OPS.H"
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
    void *light;
#line 26
    s16 dir[3];
};
struct SceneGridCellLoadView {
    char pad0[0x30];
    s32 key;
    char pad34[0x64 - 0x34];
    void *file;
    void *grid;
#line 58
};
struct Node_Items_FindPlacedObjectsByKey {
    s32 index;
    void *previous, *next;
};
struct SceneResourceOwnerView {
    char pad0[0xB8];
    void *sceneResourceHandle1;
#line 66
    void *sceneResourceHandle2;
#line 67
    void *sceneResourceHandle3;
#line 68
    void *sceneResourceHandle4;
#line 69
    void *sceneResourceHandle5;
#line 70
    void *sceneResourceHandle6;
#line 71
    void *sceneResourceHandle7;
#line 72
    void *sceneResourceHandle8;
#line 73
    char padD4[0x10];
    void *sceneResourceHandle9;
#line 75
    void *sceneResourceHandle10;
#line 76
    void *firstOptionalResource;
#line 77
    void *secondOptionalResource;
#line 78
    char padF4[0x4];
    void *thirdOptionalResource;
#line 80
    void *sceneResourceHandle11;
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
    void *block;
#line 99
    char pad24[0xE8 - 0x24];
};
struct ItemsSelectionState {
    char pad[0x1B2B0];
    void *input;
#line 104
    char pad1b2b4[0x15C];
    int mode;
    int active;
    char pad1b418[0x20];
    int selection;
};
#include "COMMON/SCENE_EFFECT_POOL.H"
typedef struct CollisionBuildHeader {
    s32 count;
    s32 offsets[5];
} CollisionBuildHeader;
typedef struct CollisionBuildList {
    s32 kind;
    s32 count;
    CollisionBuildFace items[0];
} CollisionBuildList;
/* Pack section 2 header: kind (4) plus count (4) is 8 bytes, and the face array is a zero length tail. The face
   stride is the sizeof(*tris) the builder stores in kind, read by Scene_BuildCollisionGeometry. */
_Static_assert(sizeof(CollisionBuildList) == 8, "collision face section record");
_Static_assert(__builtin_offsetof(CollisionBuildList, count) == 4, "collision face section record");
typedef union CollisionBuildMeshHandle {
    struct CacheResourceBlockView canonical;
    struct { void *data; s32 size,refs,flags; } payload;
#line 126
} CollisionBuildMeshHandle;
typedef struct CollisionBuildVertexList { s32 kind,count; CollisionBuildVertex items[0]; } CollisionBuildVertexList;
typedef struct CollisionBuildTriangleList { s32 kind,count; CollisionBuildTriangle items[0]; } CollisionBuildTriangleList;

struct ItemsPreviewStateA {
    char pad0[4];
    s32 loaded;
    char pad8[48];
    s32 directoryKey;
    char pad3C[8];
    s32 resourceFlags;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
