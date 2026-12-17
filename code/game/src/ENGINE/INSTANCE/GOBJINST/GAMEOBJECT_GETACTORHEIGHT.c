#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PROBE.H"
#include "TYPES.H"
#include "particle/GAMEOBJECT_BUILDQUATERNIONTRANSLATIONMATRIX.H"
#include "INSTHDR/INSTHDR_GETACTORSHADOWRADIUS.H"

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

extern int Lighting_BuildLitModel(int a, void *b, void *c, void *d, int e, void *f);
#if __SIZEOF_POINTER__ > 4
extern void Cache_ReplaceResourcePairFirst(int a, void *b, void *c);
#else
#line 50
extern void Cache_ReplaceResourcePairFirst(int a, int **b, void *c);
#endif
#line 51

void GameObject_BuildLitActorResource(void *levelActor, int **resourcePair) {
    struct LevelActor *object = levelActor;
    int *deref1;
    int deref2;
    int ret;

#if __SIZEOF_POINTER__ > 4
    deref2 = GUEST_GET_WORD(*GUEST_GET(*(N64cGuestPtr *)resourcePair, N64cGuestPtr *));
    ret = Lighting_BuildLitModel(deref2, 0, &object->bounds, GUEST_GET(object->animationMatrices, void *), 1, levelActor);
    Cache_ReplaceResourcePairFirst(0, resourcePair, GUEST_PTR(ret, void *));
#else
#line 58
    deref1 = *resourcePair;
    deref2 = *deref1;
    ret = Lighting_BuildLitModel(deref2, 0, &object->bounds, object->animationMatrices, 1, levelActor);
    Cache_ReplaceResourcePairFirst(0, resourcePair, GUEST_PTR(ret, void *));
#endif
#line 62
}

typedef struct InteractionDescriptor { s32 kind; char pad4[0x10]; s32 flags; } InteractionDescriptor;
typedef struct InteractionLink { char pad0[0x1C]; s32 flags; char pad20[0x83C]; s32 linked; } InteractionLink;
#if __SIZEOF_POINTER__ > 4
typedef struct InteractionActor {
    u8 kind; char pad1[0x17]; N64cGuestPtr descriptor;
    char pad1C[0xE4]; s32 flags; char pad104[0x9C]; N64cGuestPtr attached;
    char pad1A4[0x34]; N64cGuestPtr player;
} InteractionActor;
#else
#line 66
typedef struct InteractionActor {
    u8 kind; char pad1[0x17]; InteractionDescriptor *descriptor;
    char pad1C[0xE4]; s32 flags; char pad104[0x9C]; InteractionLink *attached;
    char pad1A4[0x34]; InteractionLink *player;
} InteractionActor;
#endif
s32 InstHdr_CanActorReceiveInteraction(InteractionActor *actor) {
    s32 flags;
    InteractionLink *link;
    s32 bit;
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(actor->descriptor, InteractionDescriptor *)->kind) {
#else
#line 75
    switch (actor->descriptor->kind) {
#endif
    case 11:
        if (actor->kind == 1 && (actor->flags & 0x300000) != 0) {
#if __SIZEOF_POINTER__ > 4
            link = GUEST_GET(actor->player, InteractionLink *);
#else
#line 78
            link = actor->player;
#endif
            if (g_gameSettings.local != 0 && link->linked != 0) return 0;
        }
    case 8: return 1;
#if __SIZEOF_POINTER__ > 4
    case 0: return GUEST_GET(actor->descriptor, InteractionDescriptor *)->flags & 2;
#else
#line 82
    case 0: return actor->descriptor->flags & 2;
#endif
    case 2:
        if (actor->kind != 1) return 0;
        return actor->flags & 0x10000;
    case 1:
        if (actor->kind != 1 || (actor->flags & 0x2000) == 0) return 0;
#if __SIZEOF_POINTER__ > 4
        link = GUEST_GET(actor->attached, InteractionLink *);
#else
#line 88
        link = actor->attached;
#endif
        if (link == 0) return 0;
        bit = link->flags & 0x10000;
        return !bit;
    case 4: case 5: case 7: case 10:
        if (actor->kind != 1) return 0;
        flags = actor->flags;
        if (!(flags & 0x2000)) return 0;
        return flags & 0x10000;
#if __SIZEOF_POINTER__ > 4
    case 12: return GUEST_GET(actor->descriptor, InteractionDescriptor *)->flags & 1;
#else
#line 97
    case 12: return actor->descriptor->flags & 1;
#endif
    }
    return 0;
}

f32 Gobjinst_GetActorHeight(Actor_u1 *actor) {
    Resource_u1 *resource;

    if (actor->kind == 1 && actor->active <= 0) {
        return InstHdr_GetInactiveActorHeight(actor);
    }
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(actor->resource, Resource_u1 *)->kind) {
#else
#line 108
    switch (actor->resource->kind) {
#endif
#line 109
    case 11:
        if (actor->kind == 1 && (actor->flags & 0x300000)) {
#if __SIZEOF_POINTER__ > 4
            return GUEST_GET(actor->state, State_u1 *)->heightDelta;
#else
#line 111
            return actor->state->heightDelta;
#endif
#line 112
        }
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->valueF4;
#else
#line 113
        return actor->resource->valueF4;
#endif
#line 114
    case 1:
    case 4:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value30;
#else
#line 116
        return actor->resource->value30;
#endif
#line 117
    case 8:
#if __SIZEOF_POINTER__ > 4
        resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 118
        resource = actor->resource;
#endif
#line 119
        if (resource->flags14 & 1) {
            return 122.88f;
        }
        return resource->value1C;
    case 7:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value20;
#else
#line 124
        return actor->resource->value20;
#endif
#line 125
    case 6:
        return 102.399994f;
    case 0:
    case 5:
    case 10:
    case 12:
    case 13:
    case 14:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value1C;
#else
#line 133
        return actor->resource->value1C;
#endif
#line 134
    }
    return 0.0f;
}

/* 8024D018_2.CPP */
f32 Gobjinst_GetActorRadius(Actor_u1 *actor)
{
    Resource_u1 *resource;
    f32 a;
    f32 b;
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(actor->resource, Resource_u1 *)->kind) {
#else
#line 144
    switch (actor->resource->kind) {
#endif
#line 145
    case 11:
#if __SIZEOF_POINTER__ > 4
        if (actor->kind == 1 && (actor->flags & 0x300000) && GUEST_GET(actor->state, State_u1 *)->active) {
#else
#line 146
        if (actor->kind == 1 && (actor->flags & 0x300000) && actor->state->active) {
#endif
#line 147
            return g_activePlayerActorRadius;
        }
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->valueEC;
#else
#line 149
        return actor->resource->valueEC;
#endif
#line 150
    case 0: case 5: case 8: case 10: case 12: case 13: case 14:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->radius;
#else
#line 151
        return actor->resource->radius;
#endif
#line 152
    case 1: case 4:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value28;
#else
#line 153
        return actor->resource->value28;
#endif
#line 154
    case 2:
#if __SIZEOF_POINTER__ > 4
        resource = GUEST_GET(actor->resource, Resource_u1 *);
#else
#line 155
        resource = actor->resource;
#endif
#line 156
        if (((CollisionShapeResource *)resource)->mode == 2) {
            a = ((CollisionShapeResource *)resource)->width;
            b = ((CollisionShapeResource *)resource)->height;
            if (!(b <= a)) a = b;
            b = ((CollisionShapeResource *)resource)->depth;
            if (!(a <= b)) b = a;
            return b * g_collisionShapeRadiusScale;
        }
        return ((CollisionShapeResource *)resource)->height;
    case 7:
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(actor->resource, Resource_u1 *)->value1C;
#else
#line 166
        return actor->resource->value1C;
#endif
#line 167
    default:
        return 0.0f;
    }
}

#if defined(VERSION_DE)
const float k_GameobjectGetactorheightEncodedWords[2] = {
    122.88f, 1.42f,
};
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_GOBJINST_GAMEOBJECT_GETACTORHEIGHT_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_INSTANCE_GOBJINST_GAMEOBJECT_GETACTORHEIGHT_C.H"
#endif
#endif
/* end of guest layout checks */
