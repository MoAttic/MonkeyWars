#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#define WORLD_STATIC_MODEL_INSTANCE_VIEWS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GFX.H"
#include "COMMON/MANAGER.H"
struct Access_s32_50 {
    char pad[0x50];
    s32 field;
};
struct OwnerStaticInstanceDrawDistanceFadedModel {
    char pad0[8];
    CVector3 position; /* 0x08 */
    char pad14[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr descriptor;
#else
#line 15
    struct StaticModelAnimationDescriptor *descriptor;
#endif
#line 16
    char pad1C[4];
    s32 pairedResource;
    char pad24[4];
    char transform[168];
    s32 flagsD0;
    char padD4[4];
    u16 flagsD8;
    u8 colorFrame;
    char padDB;
    u32 timer;
    s8 fade;
};
struct ModelEffectSpawnState {
    s32 paused;
    u8 pad4[0x18];
    s32 reservedWord1C;
};
struct StaticObject {
    u8 state;
    s8 model;
    char pad2;
    s8 material;
    u16 id;
    char pad6[2];
    CVector3 position;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr room;
#else
#line 41
    void *room;
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr type;
#else
#line 42
    s32 *type;
#endif
#line 43
    char pad1C[0x34];
    s32 animationKey;
    s32 animation;
    s32 resource;
    s32 resourceSize;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr renderResource;
#else
#line 48
    s32 *renderResource;
#endif
#line 49
    char pad64[4];
    char matrices[4][0x40];
    char pad168[0xC];
    f32 angle;
    char pad178[4];
    char effect[24];
    f32 scale;
    f32 height;
    u16 flags;
    char pad19E[2];
    f32 scaleTime;
    f32 frameDelta;
    char lights[24];
    s32 scene;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cached;
#else
#line 63
    Gfx *cached;
#endif
#line 64
};
struct ModelOwner {
    char pad0[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr descriptor;
#else
#line 67
    struct StaticModelMaterialDescriptor *descriptor;
#endif
#line 68
    char pad1C[4];
    s32 pairedResource;
    char pad24[4];
    char transform[168];
    s32 flagsD0;
    char padD4[4];
    u16 flagsD8;
    u8 colorFrame;
};
struct ActorSimpleInstanceSpawnModelEffect {
    u32 pad0[2];
    CVector3 position0;
    u32 pad14[2];
    CVector3 position1;
};
typedef struct ResourceObject23 {
    s8 pad0;
    s8 type;
    char pad2[0x50-2];
    s32 model;
    s32 loadedType;
    s32 resourceName;
    s32 resourceSize;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr blockNode;
#else
#line 91
    CachedResource *blockNode;
#endif
#line 92
} ResourceObject23;
extern char g_simpleObjectModelResourceTagData;
extern char g_simpModelText[];
extern char g_simpModelsIndexText[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_WORLD_STATIC_MODEL_INSTANCE_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_WORLD_STATIC_MODEL_INSTANCE_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
