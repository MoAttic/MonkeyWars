#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJB_H
#define COMMON_OBJB_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PACKED.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LEVEL_INPUT.H"

struct Shared_Placed;



struct ItemsPendingState;

struct ObjB;
typedef struct ObjB ObjB;

struct World;


struct CROMLevel_t;
struct CROMLevel_t {
    f32 m_GridDistance;
    char pad4[0xA - 0x4];
    u8 m_DirectionalLight[3];
    u8 m_AmbientLight[3];
    u8 flags; /* +0x10: the flag byte the scene resource loader and the flicker widget read */
    signed char m_Direction[3];
};
_Static_assert(offsetof(struct CROMLevel_t, flags) == 0x10, "level info record");
/* The cart record CROMLevel_t is "4 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1 1" in packaging/native/inst_cart_layouts.c:
 * 4 + 16 = 20. The struct holds the float, pad4 (6 bytes), two RGB triples, pad10 and the direction triple at 0x11. */
_Static_assert(sizeof(struct CROMLevel_t) == 20, "level info record");
_Static_assert(offsetof(struct CROMLevel_t, m_DirectionalLight) == 0xA, "level info record");
_Static_assert(offsetof(struct CROMLevel_t, m_AmbientLight) == 0xD, "level info record");
_Static_assert(offsetof(struct CROMLevel_t, m_Direction) == 0x11, "level info record");
struct CROMLevel_t;
struct SceneLightLoadView;

struct MenuPlayerPoolView;

struct SceneResourceOwnerView;
typedef struct SceneResourceOwnerView SceneResourceOwnerView;

struct MenuPlayerPoolView;
typedef struct MenuPlayerPoolView MenuPlayerPoolView;



struct CActiveLink;
typedef struct CActiveLink CActiveLink;

struct SceneLightLoadView;
typedef struct SceneLightLoadView SceneLightLoadView;

struct SceneGridCellLoadView;

struct CDLight_t;
typedef struct CDLight_t CDLight;

typedef IntrusiveList ListRec;

struct CActiveLink;
#include "COMMON/SCENE_RESOURCE_STATE.H"

struct Floats;
typedef struct Floats Floats;

struct ItemsSelectionState;
typedef struct ItemsSelectionState ItemsSelectionState;

struct Node_Items_FindPlacedObjectsByKey;

struct ObjA;
typedef struct ObjA ObjA;


struct Face;
struct Face {
    char pad0[0xE];
    u8 flags;
    u8 hidden;
    char pad10[3];
    u8 group;
};
/* 0xE + flags + hidden = 0x10, pad10 (3) + group at 0x13 = 20: one element of the world's visibility record arrays,
 * the same 20 byte stride as Record14 (the trigger readers index the same arrays by sizeof(Record14)). */
_Static_assert(sizeof(struct Face) == 20, "visibility record");
_Static_assert(offsetof(struct Face, flags) == 0xE, "visibility record");
_Static_assert(offsetof(struct Face, group) == 0x13, "visibility record");

struct Face;
typedef struct Face Face;




struct SceneResourceOwnerView;

struct ItemsPreviewStateB;

struct World;


struct Node_Items_FindPlacedObjectsByKey;
typedef struct Node_Items_FindPlacedObjectsByKey Node_Items_FindPlacedObjectsByKey;

struct ItemsPreviewStateB;
typedef struct ItemsPreviewStateB ItemsPreviewStateB;




struct CDLight_t;
/* One of the dynamic-light pool's eight 0x18-byte records, threaded through its lists by m_pPrev (+0) and m_pNext (+4). */
#include "COMMON/SCENE_RESOURCE_STATE.H"
struct CGameDynamicLight_t;

extern float g_lightDirectionLength;

struct ObjA;

struct SceneGridCellLoadView;
typedef struct SceneGridCellLoadView SceneGridCellLoadView;



struct Face;
struct SceneVisibilityGeometryView;




struct Shared_Placed;


extern short g_firstConnectedControllerPort;

struct ItemsSelectionState;







struct ItemsPendingState;
typedef struct ItemsPendingState ItemsPendingState;



struct Floats;
struct Floats {
    f32 reservedFloat;
    f32 floatAt4;
    f32 floatAt8;
    f32 floatAtC;
    f32 floatAt10;
    f32 floatAt14;
};



struct SceneVisibilityGeometryView;
typedef struct SceneVisibilityGeometryView SceneVisibilityGeometryView;

struct ObjB;
struct ObjB {
    s8 pad0;
    s8 type;
    char pad2[0x60 - 2];
    void *block;
#line 206
    char pad64[0x1C8 - 0x64];
};

struct Shared_World;
extern void **Cache_RequestWordCountedResource(s32,void **,s32,void *,s32);
extern void Scene_RelocateParticleEffectData(uintptr_t world, void ***handle);
extern void Scene_ScaleDefinitionFields(s32 unused0, void ***handle);
extern char g_sceneDirectoryResourceTag;
extern char g_objectTypesText;
extern char g_sceneGeometryResourceTag;
extern char g_sceneSectionTwelveResourceTag;
extern char g_sceneSectionFifteenResourceTag;

extern void Geometry_ExpandModelWithSentinel(uintptr_t, void *);
extern const char g_constructMapObjectIndex[];
extern u8 g_constructMapSimpModelsIndex[];
extern const char g_constructMapSimpleModel[];

typedef struct CollisionBuildVertex {
    f32 x;
    f32 y;
    f32 z;
    f32 ceiling;
} CollisionBuildVertex;
typedef union CollisionBuildTriangle { struct {
    u16 kind;
    u16 flags;
    void *v[3];
    void *adj[3];
#line 251
    s32 mask;
} fields; CGameRegion canonical; s32 words[8]; } CollisionBuildTriangle;
typedef Packed CollisionBuildFace;
extern void TransposeRecords(void *src, void *dst, s32 copyBack);

extern void *memcpy(void *, const void *, __SIZE_TYPE__);
extern void *g_spawnReferenceFloorPolygon;
extern void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *rec, s32 mode, s32 index);
#if defined(__has_include)
#endif
#endif
