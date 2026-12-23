#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS_H
#define COMMON_OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS_H
#include <stddef.h>
#include "TYPES.H"
#include "COMMON/LEVEL_INPUT.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/LOCALDECODERANGE.H"

extern float g_actorBlendedViewEffectTuning[2];


extern float g_actorPartsViewEffectTuning[2];




extern int g_actorRootMotionSampleCount;

struct SineTable;
struct SineTable {
    f32 count;
    f32 value[120];
};



extern float g_actorRootMotionBlendCoefficients[2];


struct Box70;
struct Box70 {
    CVector3 corners[8];
    char pad60[0xC];
    s32 mask;
};



struct Lookup;
struct Lookup {
    s32 drawModel;
    s32 drawShadow;
    void *camera;
    void *value;
#line 101
};




struct LevelPlacedActorRecord;



struct Lookup;
typedef struct Lookup Lookup;


struct Box70;
typedef struct Box70 Box70;

struct BlendPartBlockView;
struct BlendPartBlockView {
    u32 words[6];
};


struct TypeEntry;
typedef struct TypeEntry TypeEntry;








struct SineTable;
typedef struct SineTable SineTable;

extern float g_actorBlendedViewEffectScale;


struct TypeEntry;
struct TypeEntry {
    void *data;
#line 158
    void *callback;
#line 159
};

struct LevelPlacedActorRecord;




struct BlendPartBlockView;
typedef struct BlendPartBlockView BlendPartBlockView;



struct CollisionInfo;




struct ActorCollisionDataView;
typedef struct ActorCollisionDataView ActorCollisionDataView;

extern float g_actorGroundRotationUnitW;


struct ActorCollisionResourceView;
typedef struct ActorCollisionResourceView ActorCollisionResourceView;







struct CollisionInfo;
struct ActorCollisionResourceView;
struct ActorCollisionResourceView {
    char pad0[0xC];
    u32 collisionInfo;
#line 227
};
/* 0xC reserved bytes + the 4 byte collision info word at +0xC = 16. */
_Static_assert(sizeof(struct ActorCollisionResourceView) == 16, "actor collision resource record");
_Static_assert(offsetof(struct ActorCollisionResourceView, collisionInfo) == 0xC, "actor collision resource record");



struct ActorCollisionDataView;
struct ActorCollisionDataView {
    char pad0[0x8];
    func_80203908_S3_U124 collisionParams;
};



struct TintedPlayerRenderActor;
struct TintedPlayerRenderActor {
    char pad0[3];
    s8 renderVariant;
    u32 pad4;
    CVector3 position0;
    u32 pad14[2];
    CVector3 position1;
    u32 pad28[13];
    CQuatern rotation;
    char pad6C[0xB4 - 0x6C];
    void *poseMatrices;
    char padB8[0x140 - 0xB8];
    BlendPartBlockView blocks[4];
};

struct TintedPlayerRenderActor;
typedef struct TintedPlayerRenderActor TintedPlayerRenderActor;

typedef void (*ActorBoneBoundsCallback)(void *, void *);
extern void Graphu64_TransformBoundingBox(f32 m[4][4], ModelBoundingBox *box, ModelBoundingBox *out);

extern void Gobjinst_AdvanceActorRootMotion(void *);
extern void Scene_UpdateMovementTriggers(struct Shared_World *, struct LevelActor *, CVector3 *, CVector3 *);
extern u8 s_actorModelAllocationTag[];


/* Options passed with an actor render submission. */
typedef struct ActorRenderSettings {
    s32 drawModel;
    s32 drawShadow;
    void *camera;
    void **view;
    void **second;
    void *shadowOffset;
    s32 pad;
#line 314
} ActorRenderSettings;
#if defined(__has_include)
#endif
#endif
