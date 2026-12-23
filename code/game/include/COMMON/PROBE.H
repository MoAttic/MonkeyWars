#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_PROBE_H
#define COMMON_PROBE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"



extern float g_actorBoneAimSourceY;

extern float g_actorBoneAimAngleScale;





extern float g_actorAffineMatrixHomogeneousUnit;


struct Probe;
typedef struct Probe Probe;

struct SoundRequest;
struct SoundRequest {
    CVector3 position;
    s32 owner;
};

extern float g_actorBoneAimUpY;










struct Probe;
struct Probe {
    char pad0[0x18];
    CVector3 start;
    char pad24[0x24];
    CVector3 dir;
    char pad54[0x8C];
};

struct SoundRequest;
typedef struct SoundRequest SoundRequest;


typedef struct {
    s32 kind;
    u8 pad4[0x10];
    s32 flags14; /* 0x14 */
    f32 radius; /* 0x18: scalar-radius resource kinds */
    f32 value1C;
    f32 value20;
    u8 pad24[4];
    f32 value28;
    f32 value2C; /* 0x2C */
    f32 value30; /* 0x30: class-specific height */
    f32 value34; /* 0x34 */
    u8 pad38[4];
    f32 value3C; /* 0x3C */
    u8 pad40[0xC];
    s32 flags4C; /* 0x4C */
    f32 value50; /* 0x50 */
    u8 pad54[0x98];
    f32 valueEC;
    f32 collisionExtent; /* +0xF0: 8024E464 returns this for kind 11 collision queries. */
    f32 valueF4; /* 0xF4: player descriptor height */
    f32 valueF8; /* 0xF8 */
} Resource_u1;
_Static_assert(sizeof(Resource_u1) == 252, "pack record");

/* Kind 2 uses a collision-mode halfword followed by three shape dimensions. */
typedef struct CollisionShapeResource {
    s32 kind;
    u8 pad4[0x14];
    u16 mode; /* 0x18 */
    u8 pad1A[2];
    f32 height; /* 0x1C */
    f32 width; /* 0x20 */
    u8 pad24[4];
    f32 depth; /* 0x28 */
} CollisionShapeResource;
_Static_assert(sizeof(CollisionShapeResource) == 44, "pack record");
extern f32 g_activePlayerActorRadius;
extern f32 g_collisionShapeRadiusScale;
#if defined(__has_include)
#endif
#endif
