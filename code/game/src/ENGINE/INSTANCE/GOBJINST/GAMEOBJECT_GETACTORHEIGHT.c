#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PROBE.H"
#include "TYPES.H"
#include "particle/GAMEOBJECT_BUILDQUATERNIONTRANSLATIONMATRIX.H"
#include "INSTHDR/INSTHDR_GETACTORSHADOWRADIUS.H"
#include "ENGINE/INSTANCE/GOBJINST/GAMEOBJECT_GETACTORHEIGHT.H"

/* 8024D018.CPP */
/* Builds a 4x4 transform from a rotation quaternion (x, y, z, w) and a translation, with a zero fourth column and the corner set to the constant at g_actorAffineMatrixHomogeneousUnit. */

void GameObject_BuildQuaternionTranslationMatrix(f32 *m, f32 *q, f32 *t)
{
    f32 x = q[0];
    f32 xx = x * x;
    f32 y = q[1];
    f32 yy = y * y;
    f32 z = q[2];
    f32 zz = z * z;
    f32 w = q[3];
    f32 ww = w * w;
    f32 x2 = x + x;
    f32 xy = x2 * y;
    f32 w2 = w + w;
    f32 wz = w2 * z;
    f32 xz = x2 * z;
    f32 wy = w2 * y;
    f32 wx = w2 * x;
    f32 yz = (y + y) * z;

    m[0] = ww + xx - yy - zz;
    m[1] = xy + wz;
    m[2] = xz - wy;
    m[4] = xy - wz;
    m[5] = ww - xx + yy - zz;
    m[6] = yz + wx;
    m[8] = xz + wy;
    m[9] = yz - wx;
    m[10] = ww - xx - yy + zz;
    m[12] = t[0];
    m[13] = t[1];
    m[14] = t[2];
    m[3] = 0.0f;
    m[7] = 0.0f;
    m[11] = 0.0f;
    m[15] = g_actorAffineMatrixHomogeneousUnit;
}

#include "LIGHTING/LIT_MODEL.H"
extern void Cache_ReplaceResourcePairFirst(int a, void *b, void *c);
#line 51

void GameObject_BuildLitActorResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest) {
    void *levelActor = (void *)argument;
    int **resourcePair = (int **)loadRequest;
    struct LevelActor *object = levelActor;
    void *deref2;
    void *ret;

    deref2 = **(void ***)resourcePair;
    ret = Lighting_BuildLitModel(deref2, 0, &object->bounds, ((void *)(object->animationMatrices)), 1, levelActor);
    Cache_ReplaceResourcePairFirst(0, (void *)resourcePair, ((void *)(ret)));
#line 62
}

typedef struct InteractionDescriptor { s32 kind; char pad4[0x10]; s32 flags; } InteractionDescriptor;
_Static_assert(sizeof(InteractionDescriptor) == 24, "pack record");

/* A player of a local match waiting on a round reset takes no interaction. */
static s32 awaits_round_reset(const LevelActor *actor) {
    if (actor->kind != 1 || ((u32)actor->flags & 0x300000U) == 0) {
        return 0;
    }
    const SharedPlayer *player = ((const SharedPlayer *)(actor->behavior.animation));
    return g_gameSettings.local != 0 && player->roundResetWordA != 0;
}

/* A fighter with a state entry is open until that entry says otherwise. */
static s32 entry_allows(const LevelActor *actor) {
    if (actor->kind != 1 || ((u32)actor->flags & 0x2000U) == 0) {
        return 0;
    }
    const StateEntry *entry = ((const StateEntry *)(actor->behavior.entry));
    if (entry == 0) {
        return 0;
    }
    return !((u32)entry->flags & 0x10000U);
}

/* A shown fighter is open while it has the interaction flag. */
static s32 shown_and_open(const LevelActor *actor) {
    if (actor->kind != 1 || !((u32)actor->flags & 0x2000U)) {
        return 0;
    }
    return (s32)((u32)actor->flags & 0x10000U);
}

s32 InstHdr_CanActorReceiveInteraction(LevelActor *actor) {
    const InteractionDescriptor *definition = (const InteractionDescriptor *)(actor->definition);
    switch (definition->kind) {
    case 11:
        return !awaits_round_reset(actor);
    case 8:
        return 1;
    case 0:
        return (s32)((u32)definition->flags & 2U);
    case 2:
        return actor->kind == 1 ? (s32)((u32)actor->flags & 0x10000U) : 0;
    case 1:
        return entry_allows(actor);
    case 4:
    case 5:
    case 7:
    case 10:
        return shown_and_open(actor);
    case 12:
        return (s32)((u32)definition->flags & 1U);
    default:
        return 0;
    }
}

static f32 player_height(const LevelActor *actor) {
    if (actor->kind == 1 && ((u32)actor->flags & 0x300000U)) {
        return ((const SharedPlayer *)actor->behavior.animation)->heightDelta;
    }
    return ((const Resource_u1 *)(actor->definition))->valueF4;
}

static f32 object_height(const LevelActor *actor) {
    const Resource_u1 *resource = ((const Resource_u1 *)(actor->definition));
    if ((u32)resource->flags14 & 1U) {
        return 122.88f;
    }
    return resource->value1C;
}

f32 Gobjinst_GetActorHeight(LevelActor *actor) {
    const Resource_u1 *resource = ((const Resource_u1 *)(actor->definition));

    if (actor->kind == 1 && actor->behavior.health <= 0) {
        return InstHdr_GetInactiveActorHeight(actor);
    }
    switch (resource->kind) {
    case 11:
        return player_height(actor);
    case 1:
    case 4:
        return resource->value30;
    case 8:
        return object_height(actor);
    case 7:
        return resource->value20;
    case 6:
        return 102.399994f;
    case 0:
    case 5:
    case 10:
    case 12:
    case 13:
    case 14:
        return resource->value1C;
    default:
        return 0.0f;
    }
}

/* 8024D018_2.CPP */
static f32 player_radius(const LevelActor *actor) {
    if (actor->kind == 1 && ((u32)actor->flags & 0x300000U) && ((const SharedPlayer *)actor->behavior.animation)->mount) {
        return g_activePlayerActorRadius;
    }
    return ((const Resource_u1 *)(actor->definition))->valueEC;
}

/* The radius of a collision shape: the widest of its sizes for a box, its radius for the others. */
static f32 shape_radius(const LevelActor *actor) {
    const Resource_u1 *resource = ((const Resource_u1 *)(actor->definition));
    if (((const CollisionShapeResource *)resource)->mode != 2) {
        return resource->value1C;
    }
    f32 a = resource->value20;
    f32 b = resource->value1C;
    if (!(b <= a)) a = b;
    b = resource->value28;
    if (!(a <= b)) b = a;
    return b * g_collisionShapeRadiusScale;
}

f32 Gobjinst_GetActorRadius(LevelActor *actor)
{
    const Resource_u1 *resource = ((const Resource_u1 *)(actor->definition));
    switch (resource->kind) {
    case 11:
        return player_radius(actor);
    case 0: case 5: case 8: case 10: case 12: case 13: case 14:
        return resource->radius;
    case 1: case 4:
        return resource->value28;
    case 2:
        return shape_radius(actor);
    case 7:
        return resource->value1C;
    default:
        return 0.0f;
    }
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
