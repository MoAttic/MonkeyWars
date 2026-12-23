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

extern float g_lightVolumeUnitIntensity;

/* A model tree node: the model id, the flags, the three vertices of a triangle and the three child nodes. */
struct ModelTreeNode {
    u16 modelId;
    u16 flags;
    struct PaddedFloatView *vertices[3];
    struct ModelTreeNode *branches[3];
};

extern float g_lightVolumeSphereLookupScale;

extern float g_lightVolumePositiveBound;

extern float g_lightVolumeNegativeBound;

extern void Region_ExpandPointBounds(f32 *bounds, s32 pointCount, CVector3 *points);

extern float g_lightVolumeConeDistanceLookup[];



extern void Region_MarkMatchingNodes(struct ModelTreeNode *modelTreeNode, u16 nodeId);


extern f32 Region_SetMatchingVertexHeights(struct ModelTreeNode *modelTree, f32 height, u16 nodeId);

#endif
#if defined(__has_include)
#endif
#endif
