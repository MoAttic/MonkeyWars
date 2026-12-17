#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ACTORRESOURCEHEADER_H
#define COMMON_ACTORRESOURCEHEADER_H
#include "TYPES.H"
/* Section one of the resource selected by an actor's resource key. */
/* Section zero of the resource selected by an actor's resource key. */
typedef struct ActorResourceHeader {
    u8 headerPrefix[30];
    u16 particleScale; /* Float encoded in its high sixteen bits. */
} ActorResourceHeader;
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Variable-stride model section 5: parent, render bits and event mask read by Gastate. */
typedef struct ModelBoneRecord {
    u8 reserved0[0x64];
    s8 parent;
    u8 flags;
    u8 reserved66[6];
    u32 eventMask;
} ModelBoneRecord;
/* The impact-twist solver builds its ancestor chain at +0x14. */
typedef struct ActorBoneTwistState {
    u8 reserved0[0x12];
    s8 count;
    u8 reserved13;
    s8 ancestorBones[32];
    s8 state;
} ActorBoneTwistState;

struct ResourceLookupPointerView;
struct ResourceLookupPointerView {
    u32 pad0[3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value;
#else
#line 33
    void **value;
#endif
#line 34
};

extern float g_maskedModelViewEffectTuning[2];

struct BodyGobjinstApplyBoneTwistImpulse;
typedef struct BodyGobjinstApplyBoneTwistImpulse BodyGobjinstApplyBoneTwistImpulse;



struct LevelActor;

extern float g_affinePackUnsignedThresholdsTranslationZ[2];



struct Node75;

extern float g_maskedModelViewEffectScale;



struct ObjectList;
typedef struct ObjectList ObjectList;


struct Camera;
typedef struct Camera Camera;

struct BodyGobjinstApplyBoneTwistImpulse;
struct BodyGobjinstApplyBoneTwistImpulse {
    char pad0[0x30];
    CVector3 velocity;
};



struct ActorMatrixPackFlagsView;
struct ActorMatrixPackFlagsView {
    char pad0[0x17C];
    s32 matrixPackFlags;
};

struct ObjectList;
struct ObjectList {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr objects;
#else
#line 79
    char *objects;
#endif
#line 80
    s32 count;
};

struct ActorEffectFlagsView;
struct ActorEffectFlagsView {
    char pad0[0x2E0];
    unsigned int effectFlags;
};

extern float g_affinePackUnsignedThresholdsTranslationXY[2];

struct Scratch;
struct Scratch {
    f32 first[4];
    f32 second[4];
    f32 in[4];
    f32 out[4];
    CVector3 position;
    f32 positionPadding;
    char matrix[64];
};

struct BoneTwistSourceView;
struct BoneTwistSourceView {
    char pad0[0x12];
    s8 charges;
    char pad13;
    s8 owner;
    char pad15[3];
    CVector3 position;
};


struct Scratch;
typedef struct Scratch Scratch;


struct ActorMatrixPackFlagsView;
typedef struct ActorMatrixPackFlagsView ActorMatrixPackFlagsView;

struct Camera;
struct Camera {
    char pad0[8];
    s32 matrices;
    char pad1[4];
    s32 style;
};


struct BoneTwistSourceView;
typedef struct BoneTwistSourceView BoneTwistSourceView;


extern float g_actorDefaultOffsetValue;

extern float g_affinePackUnsignedThresholdsRowZero[2];


struct ActorAnimationResourceView;
typedef struct ActorAnimationResourceView ActorAnimationResourceView;

struct ActorAnimationResourceView;
struct ActorAnimationResourceView {
    char pad0[0x8];
    CVector3 position;
    char pad14[0xC4 - 0x14];
    s32 resource;
    char padC8[8];
    s32 resourceFlags;
    char padD4[0x100 - 0xD4];
    s32 flags;
    f32 animationTime;
    char pad108[0x1D8 - 0x108];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 153
    char * owner;
#endif
#line 154
};

struct ResourceLookupPointerView;
typedef struct ResourceLookupPointerView ResourceLookupPointerView;


extern float g_affinePackUnsignedThresholdsRowThree[2];

struct AnimInfo;
typedef struct AnimInfo AnimInfo;








struct RecGobjinstSampleBoneTranslation;


struct AnimInfo;
struct AnimInfo {
#if __SIZEOF_POINTER__ > 4
    /* Phase 2 Slice 2C: on a 64 bit host the four words below are no guest addresses. boneIndexPairs holds the token of the
     * native animation clip (PORT/ANIM_CLIP.H) that Gastate_PrepareAnimationFrames decoded, the other three are zero, and
     * the four sample indices are record numbers into the clip's channels. The guest layout (36 bytes) is unchanged. */
    N64cGuestPtr boneIndexPairs;
#else
#line 177
    char * boneIndexPairs;
#endif
#line 178
    /* The two adjacent pointers are prepared together for the native sampler. */
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr initialOrientations;
#else
#line 179
    char * initialOrientations;
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr translationFrames;
#else
#line 180
    void *translationFrames; /* 0x8 */
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rotationFrames;
#else
#line 181
    void * rotationFrames;
#endif
#line 182
    /* The sample indices follow the four host pointers. */
    s32 rotationFirst;
    char pad10[0x14 - 0x10 - sizeof(s32)];
    s32 rotationNext;
    s32 translationFirst; /* 0x18 */
    s32 translationNext; /* 0x1C */
    f32 frameBlend;
};


extern float g_affinePackUnsignedThresholdsRowTwo[2];

struct ActorEffectFlagsView;
typedef struct ActorEffectFlagsView ActorEffectFlagsView;

struct Shared_CollisionActor;

extern float g_affinePackUnsignedThresholdsRowOne[2];


extern void Gobjinst_EuropeNoOperation(void);
extern void Gobjinst_EuropeAlternateNoOperation(void);
extern void Gobjinst_EuropeExtendedNoOperation(void);
extern void Gobjinst_EuropeExtendedAlternateNoOperation(void);
/* Section five of an actor frame resource describes its rendering mode. */
struct ActorFrameMetadata {
    u8 reserved0[0x6E];
    u8 renderMode; /* 0x6E */
};

extern void Graphu64_MultiplyMatrices(f32 *, f32 *, f32 *);
extern void Geometry_DrawResourceModel(s32, s32, void *, s32, void *, s32, s32);

extern CVector3 *Region_GetNodeEdgeCross(CVector3 *out, Node75 *node);

extern const char g_unitScaleMultiplierAnimObjectInfoRev1Text[62];
#define g_unitScaleMultiplierAnimObjectInfoRev1Text STORAGE_VIEW(g_unitScaleMultiplierAnimObjectInfoRev1Text, char)
extern char g_Geometry_ExpandExtendedModelAddress;
extern char s_animModelIndexText;
extern char s_animatedModelText;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTORRESOURCEHEADER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTORRESOURCEHEADER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
