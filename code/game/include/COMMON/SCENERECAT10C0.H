#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_SCENERECAT10C0_H
#define COMMON_SCENERECAT10C0_H
#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHAREDPLAYER.H"
struct LevelActor;


struct SceneModelIdTable;
typedef struct SceneModelIdTable SceneModelIdTable;

struct Shared_World;

struct Entity;
typedef struct Entity Entity;





struct ObjectSceneDrawCachedOpaqueGeometry;

struct SceneSwitchDescriptor;
typedef struct SceneSwitchDescriptor SceneSwitchDescriptor;

struct SceneModelIdTable;
struct SceneModelIdTable {
    s32 unused;
    s32 count;
    u16 entries[1];
};
/* Two header words (8), then u16 entries (the SceneModelIdTable layout of inst_cart_layouts.c, width 2). One entry
 * pads the struct from 10 to 12 bytes. */
_Static_assert(__builtin_offsetof(struct SceneModelIdTable, entries) == 8, "scene model id table record");
_Static_assert(sizeof(struct SceneModelIdTable) == 12, "scene model id table record");


struct SceneSwitchDescriptor;
struct SceneSwitchDescriptor {
    s32 type;
    s32 flags;
    char pad8[4];
    s16 model;
    char padE[0x20 - 0xE];
    s32 kind;
};
_Static_assert(sizeof(struct SceneSwitchDescriptor) == 36, "pack record");

struct SceneSwitchDescriptor;


struct SceneLevelSwitchCollectionView;



struct Entity;



struct GlobalMode;

struct ObjectSceneDrawCachedOpaqueGeometry;
typedef struct ObjectSceneDrawCachedOpaqueGeometry ObjectSceneDrawCachedOpaqueGeometry;




struct SceneModelIdTable;


struct SceneLevelSwitchCollectionView;
typedef struct SceneLevelSwitchCollectionView SceneLevelSwitchCollectionView;




struct GlobalMode;
typedef struct GlobalMode GlobalMode;


struct ObjectSceneChangeInstanceModel;
#include "COMMON/MODEL_INSTANCE.H"



struct ObjectSceneChangeInstanceModel;
typedef struct ObjectSceneChangeInstanceModel ObjectSceneChangeInstanceModel;


typedef struct Bounds2D37 { f32 minX,minZ,maxX,maxZ; } Bounds2D37;

typedef struct DraftStreamCell { f32 minX, minZ, maxX, maxZ; s32 occupied; } DraftStreamCell;
/* Four f32 bounds (16) plus one s32 occupied word (4): 16 + 4 = 20. */
_Static_assert(sizeof(DraftStreamCell) == 20, "draft stream cell record");
typedef struct DraftStreamData { s32 count; } DraftStreamData;
typedef struct DraftStreamHandle { void *data; } DraftStreamHandle;
#line 139
typedef struct DraftStreamEntry {
    void *resource;
    void *cell;
    s16 x, z;
#line 141
} DraftStreamEntry;
typedef struct DraftStreamPair { f32 first, second; } DraftStreamPair;
struct ResourceBitGrid;
extern void Visdata_DecodeRegionGrid(struct ResourceBitGrid *, s32, s32, DraftStreamData *, CVector3 *);
#if defined(__has_include)
#endif
#endif
