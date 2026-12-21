#include "PORT/STORAGE_VIEW.H"
extern void Instcol_TestEntityContact(void *, void *, void *);
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/RENDERSORTRECORD.H"
#include "COMMON/OBJB.H"
#include "TYPES.H"
#include "CONTACTFX/INSTCOL_PROCESSENTITYCONTACTS.H"
#include "RENDER/PLAYER_ADDIMPULSE.H"
#include "include_asm.h"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/TEXTURE_REQUEST.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"

/* 8023EEF0_3.CPP */
s32 CCollision_TestSegmentPolygon(CapsuleSweep *ray, PolygonCCollisionTestSegmentPolygon *poly, s32 keep);
void Player_ReleaseObjectHandles(struct ItemsHandleOwner *);
void Graphu64_InterpolateVector(CVector3 *, f32, void *, void *);
void Events_DeliverContactEffect(void *, void *, s32, s32, CVector3, ContactEffectStyle);
s32 Particle_GetEffectResource(void *);

s32 CInstanceCollision_TestBoxFaces(BoxContactRay *ray, void *unused, BoxContactActor *actor, CVector3 *origin,
                    CVector3 *vertices, BoxContactTransform *transform, s32 index) {
    CVector3 *corners[4], *current;
    CVector3 normal, delta, hit, edge, offset;
    BoxContactPolygon polygon;
    CVector3 effectPosition;
    ContactEffectStyle style;
    ContactProjectile *projectile;
    s32 face, i, next, inside, found;
    f32 denominator, distance, fraction;
    __builtin_memset(&polygon, 0, sizeof(polygon));
    found = 0;
    for (face = 0; face < 6; face++) {
        switch (face) {
        case 0:
            corners[0] = &vertices[7]; corners[1] = &vertices[6];
            corners[2] = &vertices[5]; corners[3] = &vertices[4];
            Graphu64_SubtractVectors(&normal, &vertices[4], &vertices[0]); break;
        case 1:
            corners[0] = &vertices[4]; corners[1] = &vertices[5];
            corners[2] = &vertices[1]; corners[3] = &vertices[0];
            Graphu64_SubtractVectors(&normal, &vertices[0], &vertices[3]); break;
        case 2:
            corners[0] = &vertices[7]; corners[1] = &vertices[4];
            corners[2] = &vertices[0]; corners[3] = &vertices[3];
            Graphu64_SubtractVectors(&normal, &vertices[3], &vertices[2]); break;
        case 3:
            corners[0] = &vertices[6]; corners[1] = &vertices[7];
            corners[2] = &vertices[3]; corners[3] = &vertices[2];
            Graphu64_SubtractVectors(&normal, &vertices[2], &vertices[1]); break;
        case 4:
            corners[0] = &vertices[5]; corners[1] = &vertices[6];
            corners[2] = &vertices[2]; corners[3] = &vertices[1];
            Graphu64_SubtractVectors(&normal, &vertices[1], &vertices[0]); break;
        case 5:
            corners[0] = &vertices[0]; corners[1] = &vertices[1];
            corners[2] = &vertices[2]; corners[3] = &vertices[3];
            Graphu64_SubtractVectors(&normal, &vertices[3], &vertices[7]); break;
        }
        denominator = (normal.x * ray->direction.x + normal.y * ray->direction.y + normal.z * ray->direction.z);
        if (denominator == 0.0f) continue;
        Graphu64_SubtractVectors(&delta, origin, corners[0]);
        distance = (delta.x * normal.x + delta.y * normal.y + delta.z * normal.z);
        if (distance == 0.0f) continue;
        fraction = -distance / denominator;
        if (!(fraction < ray->nearest.t)) continue;
        hit.x = origin->x + fraction * ray->direction.x;
        hit.y = origin->y + fraction * ray->direction.y;
        hit.z = origin->z + fraction * ray->direction.z;
        inside = 1;
        for (i = 0; i < 4; i++) {
            next = i == 3 ? 0 : i + 1;
            current = corners[i];
            Graphu64_SubtractVectors(&edge, corners[next], current);
            Graphu64_SubtractVectors(&offset, &hit, current);
            if ((edge.x * offset.x + edge.y * offset.y + edge.z * offset.z) < 0.0f) { inside = 0; break; }
        }
        if (!inside) continue;
#if __SIZEOF_POINTER__ > 4
        if (InstHdr_UsesDefaultDefinitionHandling(actor)) polygon.kind = GUEST_GET(ray->material, BoxContactMaterial *)->alternateKind;
#else
#line 85
        if (InstHdr_UsesDefaultDefinitionHandling(actor)) polygon.kind = ray->material->alternateKind;
#endif
#line 86
#if __SIZEOF_POINTER__ > 4
        else polygon.kind = GUEST_GET(ray->material, BoxContactMaterial *)->kind;
#else
#line 86
        else polygon.kind = ray->material->kind;
#endif
#line 87
        polygon.type = 8;
#if __SIZEOF_POINTER__ > 4
        polygon.response = GUEST_GET(ray->material, BoxContactMaterial *)->response;
#else
#line 88
        polygon.response = ray->material->response;
#endif
#line 89
        polygon.count = 0; polygon.flags = 0;
        polygon.normal = normal; polygon.valid = 1; polygon.point = *corners[0];
        if (!CCollision_TestSegmentPolygon(ray, &polygon, 1)) continue;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(ray->nearest.actor, actor); ray->nearest.index = index;
#else
#line 92
        ray->nearest.actor = actor; ray->nearest.index = index;
#endif
#line 93
        if (transform) ray->nearest.transform = *transform;
        found = 1;
#if __SIZEOF_POINTER__ > 4
        projectile = GUEST_GET(ray->projectile, ContactProjectile *);
#else
#line 95
        projectile = ray->projectile;
#endif
#line 96
        if (projectile->type != 2 || (projectile->kind != 1044 && projectile->kind != 1069)) continue;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(projectile->owner, BoxContactActor *)== actor) {
#else
#line 97
        if (projectile->owner == actor) {
#endif
#line 98
#if __SIZEOF_POINTER__ > 4
            Player_ReleaseObjectHandles(GUEST_GET(actor->widget, struct ItemsHandleOwner *));
#else
#line 98
            Player_ReleaseObjectHandles(actor->widget);
#endif
#line 99
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(ray->projectile, ContactProjectile *)->contactState = found;
#else
#line 99
            ray->projectile->contactState = found;
#endif
#line 100
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(projectile->lastHit, BoxContactActor *)== actor) continue;
#else
#line 102
        if (projectile->lastHit == actor) continue;
#endif
#line 103
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(projectile->lastHit, actor);
#else
#line 103
        projectile->lastHit = actor;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(ray->projectile, ContactProjectile *)->ticks = 0;
#else
#line 104
        ray->projectile->ticks = 0;
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
        Graphu64_InterpolateVector(&effectPosition, ray->nearest.t, &GUEST_GET(ray->projectile, ContactProjectile *)->position, &ray->end);
#else
#line 105
        Graphu64_InterpolateVector(&effectPosition, ray->nearest.t, &ray->projectile->position, &ray->end);
#endif
#line 106
        style.kind = 5; style.flags = 0x2300; style.mode = 5;
#if __SIZEOF_POINTER__ > 4
        style.red = GUEST_GET(ray->projectile, ContactProjectile *)->color.x;
#else
#line 107
        style.red = ray->projectile->color.x;
#endif
#line 108
#if __SIZEOF_POINTER__ > 4
        style.green = GUEST_GET(ray->projectile, ContactProjectile *)->color.y;
#else
#line 108
        style.green = ray->projectile->color.y;
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
        style.blue = GUEST_GET(ray->projectile, ContactProjectile *)->color.z;
#else
#line 109
        style.blue = ray->projectile->color.z;
#endif
#line 110
#if __SIZEOF_POINTER__ > 4
        Events_DeliverContactEffect(actor, GUEST_GET(ray->projectile, void *), 2, -1, effectPosition, style);
#else
#line 110
        Events_DeliverContactEffect(actor, ray->projectile, 2, -1, effectPosition, style);
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(actor->kind, s32 *) == 11 && GUEST_GET(ray->projectile, ContactProjectile *)->kind == 1069) {
#else
#line 111
        if (*actor->kind == 11 && ray->projectile->kind == 1069) {
#endif
#line 112
#if __SIZEOF_POINTER__ > 4
            Particle_GetEffectResource(GUEST_GET(ray->projectile, void *));
#else
#line 112
            Particle_GetEffectResource(ray->projectile);
#endif
#line 113
            Player_AddImpulse(actor, 2.0f);
        }
    }
    return found;
}

/* 8023F740.CPP */
/* Tests a ray against an actor's collision boxes: an animated actor tests each of its parts in its
 * part mask whose bone sphere overlaps the ray bounds and is hit by the ray, enlarging the parts flagged
 * as soft for driven vehicles; other actors test the box of their shape bank resource, or their own box. */

s32 CCollision_IntersectSegmentBox(Ray *ray, Box *box, f32 *out);

void **Gobjinst_RequestAnimatedModelVariant(MenuPanelRoot *actor, s32 variantIndex);

void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);

void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);

void Graphu64_TransformPoints(f32 *m, f32 *in, f32 *out, u32 count);

void Cache_UnlockResource(void *cache, CacheResourceNode *resource);

void CInstanceCollision_TraceActorBounds(BoxContactRay *ray, BoxContactActor *actor, CVector3 *origin, Box *bounds) {
    CVector3 vertices[8];
    CVector3 corners[8];
    CVector3 center;
    f32 matrix[4][4];
    Box box;
    f32 t;
    s32 count;
    s32 driven;
    void **resource;
    void **shape;
    Box *own;
    CVector3 *corner;
    BoxContactPartTable *table;
    BoxContactTransform *part;
    f32 *extent;
    f32 size;
    f32 big;
    f32 radius;
    s32 soft;
    s32 i;
    s32 flags;
    PackedMatrixWords *bone;

    driven = 0;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(ray->material, BoxContactMaterial *)->flags & 0x20000) {
#else
#line 161
    if (ray->material->flags & 0x20000) {
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
        if (*GUEST_GET(actor->kind, s32 *) == 1 || *GUEST_GET(actor->kind, s32 *) == 4) {
#else
#line 162
        if (*actor->kind == 1 || *actor->kind == 4) {
#endif
#line 163
            driven = 1;
        }
    }
    soft = 0;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(actor->bones)!= 0) {
#else
#line 167
    if (actor->bones != 0) {
#endif
#line 168
        resource = Gobjinst_RequestAnimatedModelVariant(actor, actor->animation);
    } else {
        resource = 0;
    }
    if (resource != 0) {
        big = actor->scale.y;
        if (!(actor->scale.x <= big)) {
            big = actor->scale.x;
        }
        size = actor->scale.z;
        if (!(big <= size)) {
            size = big;
        }
#if __SIZEOF_POINTER__ > 4
        table = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 5);
#else
#line 180
        table = SetN64_GetPackSection(*resource, 5);
#endif
#line 181
        count = table->count;
        for (i = 0; i < count; i++) {
            part = (BoxContactTransform *)((char *)table + (i * table->stride + 8));
            if (!(part->mask & actor->partMask)) {
                continue;
            }
            if (driven) {
                flags = part->flags & 3;
                soft = 0;
                if (flags < 4) {
                    soft = flags >= 0;
                }
            }
            /* lh 0x18/0x1A/0x1C: the integer halves of elements 12, 13 (word 6, high then low) and 14 (word 7, high) */
#if __SIZEOF_POINTER__ > 4
            bone = &GUEST_GET(actor->bones, struct PackedMatrixWords *)[i];
#else
#line 196
            bone = &actor->bones[i];
#endif
#line 197
            center.x = (s16)(bone->upper[6] >> 16);
            center.y = (s16)bone->upper[6];
            center.z = (s16)(bone->upper[7] >> 16);
            radius = part->radius * size + 1.0f;
            if (soft) {
                radius *= 1.5f;
            }
            box.min.x = center.x - radius;
            box.min.y = center.y - radius;
            box.min.z = center.z - radius;
            box.max.x = center.x + radius;
            box.max.y = center.y + radius;
            box.max.z = center.z + radius;
            if (bounds->min.x < box.max.x && box.min.x < bounds->max.x && bounds->min.z < box.max.z &&
                box.min.z < bounds->max.z && bounds->min.y < box.max.y && box.min.y < bounds->max.y &&
                CCollision_IntersectSegmentBox(ray, &box, &t)) {
#if __SIZEOF_POINTER__ > 4
                Graphu64_ConvertMatrixToFloat(matrix, &GUEST_GET(actor->bones, struct PackedMatrixWords *)[i]);
#else
#line 213
                Graphu64_ConvertMatrixToFloat(matrix, &actor->bones[i]);
#endif
#line 214
                if (soft) {
                    ScaleMatrixLocal(matrix, 1.5f, 1.5f, 1.5f);
                }
                Graphu64_TransformPoints(matrix, part->corners, vertices, 8);
                CInstanceCollision_TestBoxFaces(ray, bounds, actor, origin, vertices, part, i);
            }
        }
        Cache_UnlockResource(0, resource);
        return;
    }
    shape = Cache_RequestResource(0, actor->shapeId, actor->shapeId, actor->shapeBank, 4, 0, 0, "anim object info", 1);
    if (shape != 0) {
#if __SIZEOF_POINTER__ > 4
        extent = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)shape, void *), 0);
#else
#line 225
        extent = SetN64_GetPackSection(*shape, 0);
#endif
#line 226
        corners[0].x = extent[0];
        corners[0].y = extent[1];
        corners[0].z = extent[2];
        corners[1].x = extent[3];
        corners[1].y = extent[1];
        corners[1].z = extent[2];
        corners[2].x = extent[3];
        corners[2].y = extent[1];
        corners[2].z = extent[5];
        corners[3].x = extent[0];
        corners[3].y = extent[1];
        corners[3].z = extent[5];
        corners[4].x = extent[0];
        corners[4].y = extent[4];
        corners[4].z = extent[2];
        corners[5].x = extent[3];
        corners[5].y = extent[4];
        corners[5].z = extent[2];
        corners[6].x = extent[3];
        corners[6].y = extent[4];
        corners[6].z = extent[5];
        corners[7].x = extent[0];
        corners[7].y = extent[4];
        corners[7].z = extent[5];
        Graphu64_TransformPoints(actor->transform, corners, vertices, 8);
        Cache_UnlockResource(0, shape);
    } else {
        own = &actor->box;
        corner = vertices;
        corner[0].x = own->min.x;
        corner[0].y = own->min.y;
        corner[0].z = own->min.z;
        corner[1].x = own->max.x;
        corner[1].y = own->min.y;
        corner[1].z = own->min.z;
        corner[2].x = own->max.x;
        corner[2].y = own->min.y;
        corner[2].z = own->max.z;
        corner[3].x = own->min.x;
        corner[3].y = own->min.y;
        corner[3].z = own->max.z;
        corner[4].x = own->min.x;
        corner[4].y = own->max.y;
        corner[4].z = own->min.z;
        corner[5].x = own->max.x;
        corner[5].y = own->max.y;
        corner[5].z = own->min.z;
        corner[6].x = own->max.x;
        corner[6].y = own->max.y;
        corner[6].z = own->max.z;
        corner[7].x = own->min.x;
        corner[7].y = own->max.y;
        corner[7].z = own->max.z;
    }
    CInstanceCollision_TestBoxFaces(ray, bounds, actor, origin, vertices, 0, -1);
}

/* Collect overlapping actors, sort their contact distances, and dispatch each contact within range. */
#if __SIZEOF_POINTER__ > 4
typedef struct SortedCandidate { N64cGuestPtr object; f32 distance; } SortedCandidate;
#else
#line 286
typedef struct SortedCandidate { LevelActor *object; f32 distance; } SortedCandidate;
#endif
typedef struct HitState {
    u32 flags;
    s8 mode;
} HitState;
#if __SIZEOF_POINTER__ > 4
typedef struct HitOwner {
    u8 kind;
    u8 pad1[0x117];
    N64cGuestPtr rules; /* 0x118 */
    u8 pad11C[0x10];
    N64cGuestPtr target; /* 0x12C */
} HitOwner;
#else
#line 289
typedef struct HitOwner {
    u8 kind;
    u8 pad1[0x117];
    u32 *rules; /* 0x118 */
    u8 pad11C[0x10];
    LevelActor *target; /* 0x12C */
} HitOwner;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct HitSelf {
    N64cGuestPtr owner; /* 0 */
    u8 pad4[0x3C];
    N64cGuestPtr state; /* 0x40 */
    u8 pad44[0x40];
    Box box; /* 0x84 */
    u8 pad9C[0xE0];
    f32 range; /* 0x17C */
} HitSelf;
#else
#line 296
typedef struct HitSelf {
    HitOwner *owner; /* 0 */
    u8 pad4[0x3C];
    HitState *state; /* 0x40 */
    u8 pad44[0x40];
    Box box; /* 0x84 */
    u8 pad9C[0xE0];
    f32 range; /* 0x17C */
} HitSelf;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 456
extern GUEST_PTR_FIELD(void *) g_collisionCurrentActor;
#define g_collisionCurrentActor STORAGE_VIEW(g_collisionCurrentActor, LevelActor **)
#endif
extern char CInstanceCollision_SwapSortedContacts[], CInstanceCollision_CompareSortedContacts[];
extern void PpDecom_QuickSortRecords(char *base, u32 num, u32 width, s32 (*compare)(void *, void *), void (*swap)(void *, void *));
extern void CInstanceCollision_BuildSweepQuery(void *, void *);
void InstCol_ProcessEntityContacts(HitSelf *self) {
#if __SIZEOF_POINTER__ > 4
    HitState *state = GUEST_GET(self->state, HitState *);
#else
#line 461
    HitState *state = self->state;
#endif
    u8 scratch[48];
    SortedCandidate list[32];
    SortedCandidate *entry;
    u8 *ownerPosition;
    HitOwner *owner;
    Shared_World *world;
    Shared_Game *game;
    LevelActor *candidate;
    s32 total;
    s32 count;
    s32 i, contactIndex;
    s32 kind;
    f32 distance;
    if (state->mode == 0 || !(state->flags & 0x10000)) {
        return;
    }
    entry = list;
    count = i = 0;
#if __SIZEOF_POINTER__ > 4
    owner = GUEST_GET(self->owner, HitOwner *);
#else
#line 480
    owner = self->owner;
#endif
    ownerPosition = (u8 *)owner + 8;
    world = &g_world;
    total = world->moverCount;
    for (; i < total; i++) {
        if (count >= 32) break;
#if __SIZEOF_POINTER__ > 4
        candidate = GUEST_GET(world->movers[i], LevelActor *);
#else
#line 336
        candidate = world->movers[i];
#endif
#line 337
        if ((LevelActor *)owner == candidate) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        if (state->mode == 7 && GUEST_GET(*(N64cGuestPtr *)GUEST_GET(g_collisionCurrentActor, void *), void *) == candidate) {
#else
#line 340
        if (state->mode == 7 && *g_collisionCurrentActor == candidate) {
#endif
            continue;
        }
        if ((state->flags & 0x8000) && candidate->type == 1615) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        if (owner->kind == 2 && GUEST_GET(owner->target, LevelActor *) == candidate) {
#else
#line 346
        if (owner->kind == 2 && owner->target == candidate) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (*GUEST_GET(owner->rules, u32 *) & 0x40) {
#else
#line 347
            if (*owner->rules & 0x40) {
#endif
                continue;
            }
#if __SIZEOF_POINTER__ > 4
            kind = *GUEST_GET(candidate->definition, s32 *);
#else
#line 350
            kind = *(s32 *)candidate->definition;
#endif
#line 351
            if (kind == 1 || kind == 4) {
                continue;
            }
        }
        if (!(self->box.max.x > candidate->bounds.min.x)) continue;
        if (!(self->box.min.x < candidate->bounds.max.x)) continue;
        if (!(self->box.max.z > candidate->bounds.min.z)) continue;
        if (!(self->box.min.z < candidate->bounds.max.z)) continue;
        if (!(self->box.max.y > candidate->bounds.min.y)) continue;
        if (!(self->box.min.y < candidate->bounds.max.y)) continue;
        if (CCollision_IntersectSegmentBox(self, &candidate->bounds, &distance) != 0) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(entry->object, candidate);
#else
            entry->object = candidate;
#endif
            entry->distance = distance;
            count++;
            entry++;
        }
    }
    if (count == 0) {
        return;
    }
    PpDecom_QuickSortRecords(list, count, 8, CInstanceCollision_CompareSortedContacts, CInstanceCollision_SwapSortedContacts);
    entry = list;
    for (contactIndex = 0; contactIndex < count; contactIndex++, entry++) {
        if (!(entry->distance < self->range)) {
            return;
        }
#if __SIZEOF_POINTER__ > 4
        candidate = GUEST_GET(entry->object, LevelActor *);
#else
        candidate = entry->object;
#endif
        if ((candidate->flags & 0x300000) && (game = &g_gameSettings)->local == 0) {
            CInstanceCollision_BuildSweepQuery(self, scratch);
            Instcol_TestEntityContact(self, scratch, candidate);
        } else {
            CInstanceCollision_TraceActorBounds(self, candidate, ownerPosition, &self->box);
        }
    }
}

#if defined(VERSION_US)
unsigned int k_InstcolProcessentitycontactsEncodedWords[3] = {
    0x0000000A, 0x00080084, 0x0500000A,
};
#endif

#if defined(VERSION_EU)
unsigned int k_InstcolProcessentitycontactsEncodedWordsBlock2[3] = {
    0x8E430038, 0x02601021, 0x00761821,
};
#endif

#if defined(VERSION_DE)
float k_InstcolProcessentitycontactsEncodedWordsBlock1[3] = {
    1.0f, -1.0f, 1.0f,
};
#endif
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_UNICOL_INSTCOL_INSTCOL_PROCESSENTITYCONTACTS_C.H")
#include "../../../../include/PORT/GUEST_CHECKS/SRC_ENGINE_UNICOL_INSTCOL_INSTCOL_PROCESSENTITYCONTACTS_C.H"
#endif
#endif
/* end of guest layout checks */
