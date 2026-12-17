#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H
#define COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "COMMON/ITEMRECAT20V1.H"
struct SharedModelTintMaterial;
typedef struct SharedModelTintMaterial SharedModelTintMaterial;

struct GeometryModelInstanceEntry;
struct GeometryModelInstanceEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr data;
#else
#line 11
    s32 *data;
#endif
#line 12
    s32 modelParamFirst;
    s32 modelParamSecond;
    s32 modelParamThird;
    u16 sourceHalfFirst;
    u16 sourceHalfSecond;
    s32 modelParamFourth;
    s32 reservedWord;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 19
    struct GeometryModelInstanceEntry *next;
#endif
#line 20
};

struct ResourceSource;
struct ResourceSource {
    s32 flags;
    u16 id;
    u8 pad6[0x11];
    u8 environmentAlpha; /* 0x17, the intensity pass's primitive alpha */
    u16 copiedHalfFirst;
    u16 copiedHalfSecond;
};

struct GeometryModelInstanceEntry;
struct NodeGeometryGroupModelInstances;
struct ResourceSource;
struct NodeGeometryGroupModelInstances {
    u32 key;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 37
    struct ResourceSource *source;
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 38
    struct GeometryModelInstanceEntry *head;
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 39
    struct GeometryModelInstanceEntry *tail;
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 40
    struct NodeGeometryGroupModelInstances *prev;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 41
    struct NodeGeometryGroupModelInstances *next;
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 42
    struct NodeGeometryGroupModelInstances *left;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 43
    struct NodeGeometryGroupModelInstances *right;
#endif
#line 44
};

extern void Geometry_BeginModelBatch(void);

struct Material;
typedef struct Material Material;

extern void Geometry_InvalidateMaterialKeys(void);

struct GeometryModelInstanceEntry;
typedef struct GeometryModelInstanceEntry GeometryModelInstanceEntry;

extern u32 g_geometryPreviousModePreset;

extern void Geometry_SelectEffectModes(void);

extern float g_geometryLightDirectionScale;


struct ResourceSource;
typedef struct ResourceSource ResourceSource;

struct Owner104;
typedef struct Owner104 Owner104;

extern int g_geometryOverrideMaterial;



struct NodeGeometryGroupModelInstances;
typedef struct NodeGeometryGroupModelInstances NodeGeometryGroupModelInstances;

/* The material group trees and their in-order lists (Geometry_GroupModelInstances builds them, the draw walks them, the
 * batch reset clears them). A node's key is one word, id << 8 | (u8)pass: its pass is the key's low byte by meaning. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_opaqueMaterialGroupTree;
#else
#line 134
extern NodeGeometryGroupModelInstances *g_opaqueMaterialGroupTree;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_opaqueMaterialGroupList;
#else
#line 135
extern NodeGeometryGroupModelInstances *g_opaqueMaterialGroupList;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_translucentMaterialGroupTree;
#else
#line 136
extern NodeGeometryGroupModelInstances *g_translucentMaterialGroupTree;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_translucentMaterialGroupList;
#else
#line 137
extern NodeGeometryGroupModelInstances *g_translucentMaterialGroupList;
#endif

struct Material;

struct Owner104;

extern void Geometry_NoOperation(void);

extern void Geometry_InitializeModelRenderState(void);

extern void Geometry_FlushModelBatch(void);

struct SharedModelTintMaterial;



struct SceneModelBankView;
struct ObjectSceneChangeInstanceModel;

struct MeshMaterial;
struct CROMSection;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
