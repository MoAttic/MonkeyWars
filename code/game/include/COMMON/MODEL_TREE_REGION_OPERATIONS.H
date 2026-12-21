#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MODEL_TREE_REGION_OPERATIONS_H
#define COMMON_MODEL_TREE_REGION_OPERATIONS_H
struct ModelTreeNode;
#ifndef COMMON_MODEL_TREE_REGION_OPERATIONS_DECLARATIONS_H
#define COMMON_MODEL_TREE_REGION_OPERATIONS_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
extern void Region_UnmarkMatchingNodes(struct ModelTreeNode *modelTreeNode, u16 nodeId);

extern void Gregion_NoOperation(void);

extern void Region_ClearNodeGroupFlag(void *modelTreeNode);


extern float g_regionCeilingDefaultUp;

extern void Region_SetNodeGroupFlag(void *modelTreeNode);

extern float g_lightVolumeSphereDistanceLookup[];

extern float g_regionVerticalPolygonMeanScale;

extern float g_lightVolumeConeLookupScale;


extern float g_regionMissingPolygonHeight;

union RegionVertexReference;
typedef union RegionVertexReference RegionVertexReference;




extern float g_lightVolumeUnitIntensity;





union RegionVertexReference;
union RegionVertexReference {
    void *v0;
    void *v1;
#line 46
};

struct RegionTriangleVertexView;
struct RegionTriangleVertexView {
    char pad0[0x4];
    void *firstVertex;
#line 50
#line 51
    void *secondVertex;
#line 52
#line 53
    void *thirdVertex;
#line 54
#line 55
    RegionVertexReference firstBranch;
    RegionVertexReference secondBranch;
    RegionVertexReference thirdBranch;
};




extern float g_lightVolumeSphereLookupScale;

extern float g_lightVolumePositiveBound;

struct RegionTriangleVertexView;
typedef struct RegionTriangleVertexView RegionTriangleVertexView;

extern float g_lightVolumeNegativeBound;

extern void Region_ExpandPointBounds(f32 *bounds, s32 pointCount, CVector3 *points);

extern float g_lightVolumeConeDistanceLookup[];



extern void Region_MarkMatchingNodes(struct ModelTreeNode *modelTreeNode, u16 nodeId);


/* Shared object layout established by model-tree consumers. */
struct ModelTreeNode {
    u16 modelId; /* 0x00 */
    u16 flags; /* 0x02 */
    u8 padding004[0xC];
    void *branches[3];
#line 89
};

extern f32 Region_SetMatchingVertexHeights(u16 *modelTree, f32 height, u16 nodeId);

#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
