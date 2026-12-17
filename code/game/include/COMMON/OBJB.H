#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OBJB_H
#define COMMON_OBJB_H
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
    char pad10;
    signed char m_Direction[3];
};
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
struct CActiveLink {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 62
    struct CActiveLink *prev;
#endif
#line 63
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 63
    struct CActiveLink *next;
#endif
#line 64
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr object;
#else
#line 64
    struct Record14 *object;
#endif
#line 65
    f32 remaining;
};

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
struct CDLight_t {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pPrev;
#else
#line 114
    struct CDLight_t *m_pPrev;
#endif
#line 115
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pNext;
#else
#line 115
    struct CDLight_t *m_pNext;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr m_pROMLight;
#else
#line 116
    void *m_pROMLight;
#endif
#line 117
    f32 m_ColorFade;
    s16 x, y, z;
    s16 m_bEnabled;
};
struct CGameDynamicLight_t;

extern float g_lightDirectionLength;

struct ObjA;

struct SceneGridCellLoadView;
typedef struct SceneGridCellLoadView SceneGridCellLoadView;



struct Face;
struct SceneVisibilityGeometryView;
struct SceneVisibilityGeometryView {
    char pad0[0x80];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tree;
#else
#line 136
    void *tree;
#endif
#line 137
    char pad84[0x11C0 - 0x84];
    s32 nfaces;
    s32 nedges;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr verts;
#else
#line 140
    void *verts;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr edgeData;
#else
#line 141
    void *edgeData;
#endif
#line 142
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr faces;
#else
#line 142
    struct Face *faces;
#endif
#line 143
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr edges;
#else
#line 143
    struct Face *edges;
#endif
#line 144
    IntrusiveList listA;
    IntrusiveList listB;
    CActiveLink buckets[48];
    char pad1500[0x1B40C - 0x1500];
    s32 group;
};



struct Shared_Placed;


extern short g_firstConnectedControllerPort;

struct ItemsSelectionState;



struct MenuEntryPoolCountView;
struct MenuEntryPoolEntry {
    char pad0[0x228];
};




struct ItemsPendingState;
typedef struct ItemsPendingState ItemsPendingState;

struct MenuEntryPoolCountView;
typedef struct MenuEntryPoolCountView MenuEntryPoolCountView;


struct Floats;
struct Floats {
    f32 reservedFloat;
    f32 floatAt4;
    f32 floatAt8;
    f32 floatAtC;
    f32 floatAt10;
    f32 floatAt14;
};



struct ItemsHandleOwner;
struct ItemsHandleOwner {
    char pad[0x11BC];
    s32 first;
    s32 second;
};
typedef struct ItemsHandleOwner ResourceHandleOwner;

struct SceneVisibilityGeometryView;
typedef struct SceneVisibilityGeometryView SceneVisibilityGeometryView;

struct ObjB;
struct ObjB {
    s8 pad0;
    s8 type;
    char pad2[0x60 - 2];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr block;
#else
#line 205
    void **block;
#endif
#line 206
    char pad64[0x1C8 - 0x64];
};

struct Shared_World;
extern void **Cache_RequestWordCountedResource(s32,void **,s32,void *,s32);
extern s32 g_sceneParticleEffectSectionTag;
extern s32 g_sceneGeometrySectionTag;
extern const char g_cartridgeIndex[16];
#define g_cartridgeIndex STORAGE_VIEW(g_cartridgeIndex, char)
extern char g_sceneDirectoryResourceTag;
extern const char g_textureSetsIndex[19];
#define g_textureSetsIndex STORAGE_VIEW(g_textureSetsIndex, char)
extern char g_objectTypesText;
extern const char g_objectsIndex[14];
#define g_objectsIndex STORAGE_VIEW(g_objectsIndex, char)
extern char g_sceneGeometryResourceTag;
extern const char g_particleEffects[17];
#define g_particleEffects STORAGE_VIEW(g_particleEffects, char)
extern const char g_binariesIndexText[15];
#define g_binariesIndexText STORAGE_VIEW(g_binariesIndexText, char)
extern const char g_particleSwooshes[18];
#define g_particleSwooshes STORAGE_VIEW(g_particleSwooshes, char)
extern char g_sceneSectionTwelveResourceTag;
extern const char g_warpDests[11];
#define g_warpDests STORAGE_VIEW(g_warpDests, char)
extern const unsigned char g_curves[7];
#define g_curves STORAGE_VIEW(g_curves, char)
extern const char g_rumbleLabels[21];
#define g_rumbleLabels STORAGE_VIEW(g_rumbleLabels, char)
extern char g_sceneSectionFifteenResourceTag;
extern const char g_graphicsetType[16];
#define g_graphicsetType STORAGE_VIEW(g_graphicsetType, char)
extern const char g_graphicsetIndex[17];
#define g_graphicsetIndex STORAGE_VIEW(g_graphicsetIndex, char)
extern const char g_cinemasIndexText[14];
#define g_cinemasIndexText STORAGE_VIEW(g_cinemasIndexText, char)
extern const char g_linkGroupTypes[17];
#define g_linkGroupTypes STORAGE_VIEW(g_linkGroupTypes, char)
extern const char g_constructBlLevelDataIndex[37];
#define g_constructBlLevelDataIndex STORAGE_VIEW(g_constructBlLevelDataIndex, char)
extern const char g_bloodlustWeaponData[22];
#define g_bloodlustWeaponData STORAGE_VIEW(g_bloodlustWeaponData, char)

extern void Geometry_ExpandModelWithSentinel(s32, s32);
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr v[3];
    N64cGuestPtr adj[3];
#else
#line 249
    CollisionBuildVertex *v[3];
    union CollisionBuildTriangle *adj[3];
#endif
#line 251
    s32 mask;
} fields; CGameRegion canonical; s32 words[8]; } CollisionBuildTriangle;
typedef Packed CollisionBuildFace;
extern void SetN64_TransposeRecords(void *src, void *dst, s32 copyBack);

extern void *memcpy(void *, const void *, __SIZE_TYPE__);
extern s32 g_spawnReferenceFloorPolygon;
extern void Player_InitActorParts(SharedPlayer *player, LevelPlacedActorRecord *rec, s32 mode, s32 index);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJB_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJB_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
