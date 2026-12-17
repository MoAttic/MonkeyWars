#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OBJRECAT4V7_H
#define COMMON_OBJRECAT4V7_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct AttachmentEffectBinding;
typedef struct AttachmentEffectBinding AttachmentEffectBinding;

extern float g_fullFixedMatrixElement13ConversionConstants[2];

extern float g_randomDirectionZRangeConstants[2];

extern float g_matrixUnpackHomogeneousScale;

extern float g_fullFixedMatrixElement4ConversionConstants[2];

extern float g_affineFixedMatrixElement2ConversionConstants[2];

extern void Geometry_SetPrimitiveColorOverride(unsigned char first, unsigned char second, unsigned char third, unsigned char fourth);

extern float g_quaternionOppositeDirectionThreshold;

struct MaterialTreeNode;
typedef struct MaterialTreeNode MaterialTreeNode;

extern float g_quaternionAxisNormalizeScale;

struct AttachmentEffectActorView;
typedef struct AttachmentEffectActorView AttachmentEffectActorView;

extern float g_fullFixedMatrixElement8ConversionConstants[2];

extern float g_quaternionMatrixUnitScale;


extern float g_affineFixedMatrixElement14ConversionConstants[2];

extern float g_affineFixedMatrixElement9ConversionConstants[2];

extern float g_affineFixedMatrixElement5ConversionConstants[2];

extern float g_fullFixedMatrixElement9ConversionConstants[2];

extern float g_quaternionInterpolationThresholdConstants[2];

extern float g_matrixAndSlerpUnitConstants[2];

extern void Geometry_SwitchRenderMicrocode(void);

extern float g_fullFixedMatrixElement3ConversionConstants[2];

extern float g_fullFixedMatrixElement2ConversionConstants[2];

extern float g_fullFixedMatrixElement6ConversionConstants[2];

struct AttachmentEffectBinding;

extern unsigned char g_primitiveColorOverrideBlue;

extern float g_quaternionParallelDirectionThreshold;

extern float g_quaternionNormalizeConstants[2];

extern unsigned char g_primitiveColorOverrideEnabled;

extern float g_affineFixedMatrixElement4ConversionConstants[2];

struct ModelBoundingBox;
typedef struct ModelBoundingBox ModelBoundingBox;

struct TreeNode;

extern unsigned char g_primitiveColorOverrideGreen;

extern float g_fullFixedMatrixElement10ConversionConstants[2];

extern float g_affineFixedMatrixElement13ConversionConstants[2];

extern float g_randomDirectionRotationNormalizeConstants[2];

extern void Geometry_ClearMaterialGroups(void);

struct MaterialTreeNode;
struct MaterialTreeNode {
    u32 key;
    char pad4[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 87
    struct MaterialTreeNode *left;
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 88
    struct MaterialTreeNode *right;
#endif
#line 89
};

extern float g_randomDirectionPairNormalizeConstants[2];

extern float g_affineFixedMatrixElement6ConversionConstants[2];

struct TreeNode;
typedef struct TreeNode TreeNode;

extern float g_randomDirectionYRangeConstants[2];

extern void *Geometry_FindMaterialNodeOrParent(MaterialTreeNode **root, u32 materialKey);

extern float g_fullFixedMatrixElement5ConversionConstants[2];

extern float g_affineFixedMatrixElement8ConversionConstants[2];

extern float g_fullFixedMatrixElement7ConversionConstants[2];

struct ModelAttachmentEffect;

extern float g_fullFixedMatrixElement12ConversionConstants[2];

extern void Geometry_ResetDisplayListState(int *state);

extern float g_fullFixedMatrixElement15ConversionConstants[2];

extern float g_fullFixedMatrixElement1ConversionConstants[2];

extern float g_affineFixedMatrixElement1ConversionConstants[2];

extern void Geometry_LoadRenderMicrocode(void);

struct ModelAttachmentEffect;
typedef struct ModelAttachmentEffect ModelAttachmentEffect;

extern float g_quaternionSlerpUnitScale;

extern float g_randomDirectionNormalizeScale;

extern void Geometry_RefreshMaterialResources(void **modelResource);

struct ModelBoundingBox;
struct ModelBoundingBox {
    f32 min[3];
    f32 max[3];
};

extern unsigned char g_primitiveColorOverrideRed;


extern float g_affineFixedMatrixElement0ConversionConstants[2];

extern float g_quaternionIdentityW;


extern float g_inputDirectionNormalizeScale[2];

extern float g_fullFixedMatrixElement14ConversionConstants[2];

extern float g_fullFixedMatrixElement11ConversionConstants[2];

struct AttachmentTable;
typedef struct AttachmentTable AttachmentTable;

extern float g_quaternionDirectionUnitScale;

extern float g_quaternionInterpolationUnitScale;

struct AttachmentTable;

extern float g_quaternionHalfAngleScale;

extern float g_affineFixedMatrixElement10ConversionConstants[2];

struct AttachmentEffectActorView;

extern float g_affineFixedMatrixElement12ConversionConstants[2];


/* Reference stored in section zero of a resource entry. */
typedef struct ResourceSectionReference {
    s32 prefix[2];
    s32 resource;
} ResourceSectionReference;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT4V7_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT4V7_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
