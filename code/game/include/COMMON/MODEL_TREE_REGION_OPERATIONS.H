#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr v0;
    N64cGuestPtr v1;
#else
#line 44
    void * v0;
    u16 * v1;
#endif
#line 46
};

struct RegionTriangleVertexView;
struct RegionTriangleVertexView {
    char pad0[0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstVertex;
#else
#line 49
    char * firstVertex;
#endif
#line 50
#if __SIZEOF_POINTER__ > 4
    char pad4[GUEST_PAD(0x8 - 0x4 - sizeof(N64cGuestPtr))];
#else
#line 50
    char pad4[GUEST_PAD(0x8 - 0x4 - sizeof(char*))];
#endif
#line 51
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr secondVertex;
#else
#line 51
    char * secondVertex;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    char pad8[GUEST_PAD(0xC - 0x8 - sizeof(N64cGuestPtr))];
#else
#line 52
    char pad8[GUEST_PAD(0xC - 0x8 - sizeof(char*))];
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thirdVertex;
#else
#line 53
    char * thirdVertex;
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    char padC[GUEST_PAD(0x10 - 0xC - sizeof(N64cGuestPtr))];
#else
#line 54
    char padC[GUEST_PAD(0x10 - 0xC - sizeof(char*))];
#endif
#line 55
    RegionVertexReference firstBranch;
    char pad10[GUEST_PAD(0x14 - 0x10 - sizeof(RegionVertexReference))];
    RegionVertexReference secondBranch;
    char pad14[GUEST_PAD(0x18 - 0x14 - sizeof(RegionVertexReference))];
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr branches[3];
#else
#line 88
    struct ModelTreeNode *branches[3]; /* 0x10 */
#endif
#line 89
};

extern f32 Region_SetMatchingVertexHeights(u16 *modelTree, f32 height, u16 nodeId);

#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MODEL_TREE_REGION_OPERATIONS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MODEL_TREE_REGION_OPERATIONS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
