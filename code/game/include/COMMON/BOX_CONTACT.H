#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_BOX_CONTACT_H
#define COMMON_BOX_CONTACT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MOTION_STEP.H"
struct ItemsHandleOwner;
/* The bone matrices are the words Graphu64_PackFixedMatrix stores (upper: integer halves of two elements per word, the
 * even element high), so a reader takes an element's integer half from its word, never a halfword by address. */
struct PackedMatrixWords;
typedef struct BoxContactActor {
    u8 reserved0;
    s8 animation;
    u8 reserved2[0x16];
    void *kind;
#line 14
    u8 reserved1C[0x34];
    CVector3 scale;
    u8 reserved5C[0x18];
    f32 transform[4][4];
    u8 reservedB4[4];
    void *bones;
#line 20
    u8 reservedBC[8];
    s32 shapeId;
    u8 reservedC8[8];
    s32 shapeBank;
    u8 reservedD4[0x14];
    Box box;
    u8 reserved100[0x7C];
    u32 partMask;
    u8 reserved180[0x58];
    void *widget;
#line 30
} BoxContactActor;
typedef struct ContactProjectile {
    u8 type;
    u8 reserved1[3];
    u16 kind;
    u8 reserved6[2];
    CVector3 position;
    u8 reserved14[8];
    CVector3 color;
    u8 reserved28[0x104];
    void *owner;
#line 41
    u8 reserved130[4];
    s32 ticks;
    u8 reserved138[4];
    void *lastHit;
#line 45
    u8 reserved140[12];
    u16 contactState;
} ContactProjectile;
/* A collision part: its eight box corners, a sphere radius, flags and the part mask it belongs to. */
typedef struct BoxContactTransform {
    CVector3 corners[8];
    f32 radius;
    u8 reserved64;
    u8 flags;
    u8 reserved66[6];
    u32 mask;
} BoxContactTransform;
typedef struct BoxContactPolygon {
    s32 type;
    f32 response;
    s32 kind;
    s32 count;
    s32 flags;
    s32 valid;
    CVector3 point;
    u8 reserved24[0x24];
    CVector3 normal;
    void *actor;
#line 74
    s32 index;
    BoxContactTransform transform;
    f32 t;
    CVector3 hit;
} BoxContactPolygon;
/* The parts of an animated shape: the byte stride of each part, then the part count; parts follow. */
typedef struct BoxContactPartTable {
    s32 stride;
    s32 count;
} BoxContactPartTable;
_Static_assert(sizeof(BoxContactTransform) == sizeof(Block70), "the contact part is the motion block");

/* Keeps a box contact as the nearest contact of a motion. */
static inline void ActorMotion_StoreNearestBoxContact(ActorMotion *motion, const BoxContactPolygon *polygon) {
    motion->collisionState = polygon->type;
    motion->damping = polygon->response;
    motion->mode = polygon->kind;
    motion->contactAuxValue = polygon->count;
    motion->contactValue = polygon->flags;
    motion->contactCount = polygon->valid;
    motion->contacts[0] = polygon->point;
    __builtin_memcpy(&motion->contacts[1], polygon->reserved24, sizeof(motion->contacts[1]) * 3);
    motion->normal = polygon->normal;
    motion->hitActor = (LevelActor *)polygon->actor;
    motion->blockValue = polygon->index;
    __builtin_memcpy(&motion->block10C, &polygon->transform, sizeof(motion->block10C));
    motion->blend = polygon->t;
    motion->interpolated = polygon->hit;
}
typedef struct ContactEffectStyle {
    s16 kind, flags;
    s8 mode, red, green, blue;
} __attribute__((aligned(4))) ContactEffectStyle;
#if defined(__has_include)
#endif
#endif
