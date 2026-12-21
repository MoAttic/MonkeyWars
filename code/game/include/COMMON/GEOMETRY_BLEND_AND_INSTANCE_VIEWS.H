#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H
#define COMMON_GEOMETRY_BLEND_AND_INSTANCE_VIEWS_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct SharedModelTintMaterial;
typedef struct SharedModelTintMaterial SharedModelTintMaterial;

struct GeometryModelInstanceEntry;
struct GeometryModelInstanceEntry {
    void *data;
#line 12
    void *matrix;
    void *lights;
    void *vertices;
    u16 sourceHalfFirst;
    u16 sourceHalfSecond;
    s32 segmented;
    s32 reservedWord;
    void *next;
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
    void *source;
#line 38
    void *head;
#line 39
    void *tail;
#line 40
    void *prev;
#line 41
    void *next;
#line 42
    void *left;
#line 43
    void *right;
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
extern void *g_opaqueMaterialGroupTree;
extern void *g_opaqueMaterialGroupList;
extern void *g_translucentMaterialGroupTree;
extern void *g_translucentMaterialGroupList;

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
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
