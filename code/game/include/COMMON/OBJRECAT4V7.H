#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT4V7_H
#define COMMON_OBJRECAT4V7_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
struct AttachmentEffectBinding;
typedef struct AttachmentEffectBinding AttachmentEffectBinding;


extern float g_randomDirectionZRangeConstants[2];

extern float g_matrixUnpackHomogeneousScale;


extern void Geometry_SetPrimitiveColorOverride(unsigned char first, unsigned char second, unsigned char third, unsigned char fourth);


extern float g_quaternionMatrixUnitScale;


extern float g_quaternionInterpolationThresholdConstants[2];

extern float g_matrixAndSlerpUnitConstants[2];


struct AttachmentEffectBinding;

extern unsigned char g_primitiveColorOverrideBlue;

extern float g_quaternionNormalizeConstants[2];

extern unsigned char g_primitiveColorOverrideEnabled;


struct ModelBoundingBox;
typedef struct ModelBoundingBox ModelBoundingBox;

struct TreeNode;

extern unsigned char g_primitiveColorOverrideGreen;


extern float g_randomDirectionRotationNormalizeConstants[2];


extern float g_randomDirectionPairNormalizeConstants[2];


struct TreeNode;
typedef struct TreeNode TreeNode;

extern float g_randomDirectionYRangeConstants[2];


struct ModelAttachmentEffect;


struct ModelAttachmentEffect;
typedef struct ModelAttachmentEffect ModelAttachmentEffect;

extern float g_quaternionSlerpUnitScale;

extern float g_randomDirectionNormalizeScale;


struct ModelBoundingBox;
struct ModelBoundingBox {
    f32 min[3];
    f32 max[3];
};

extern unsigned char g_primitiveColorOverrideRed;


extern float g_quaternionIdentityW;


extern float g_inputDirectionNormalizeScale[2];


struct AttachmentTable;
typedef struct AttachmentTable AttachmentTable;

extern float g_quaternionInterpolationUnitScale;

struct AttachmentTable;


/* Reference stored in section zero of a resource entry. */
typedef struct ResourceSectionReference {
    s32 prefix[2];
    s32 resource;
} ResourceSectionReference;
#if defined(__has_include)
#endif
#endif
