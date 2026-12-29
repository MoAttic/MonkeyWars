extern void CRenderSortRecord_Swap();
extern int CRenderSortRecord_CompareDepth();
extern void Instcol_TestEntityContact(void *, void *, void *);
extern int InstHdr_UsesDefaultDefinitionHandling(struct LevelActor *source);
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
#include "RENDER/PLAYER_ADDSLOWMOTION.H"
#include "include_asm.h"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/TEXTURE_REQUEST.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/COLLISION_CURRENT_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TRIALS/BOSS_MATCH.H"

/* 8023EEF0_3.CPP */
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, BoxContactPolygon *poly, s32 keep);
void Player_ReleaseObjectHandles(struct ItemsHandleOwner *);
void Graphu64_InterpolateVector(CVector3 *, f32, void *, void *);
void Events_DeliverContactEffect(void *, void *, s32, s32, CVector3, ContactEffectStyle);
void *Particle_GetEffectResource(void *);

s32 CInstanceCollision_TestBoxFaces(ActorMotion *ray, LevelActor *actor, CVector3 *origin,
                    CVector3 *vertices, BoxContactTransform *transform, s32 index) {
    CVector3 *corners[4], *current;
    CVector3 normal, delta, hit, edge, offset;
    BoxContactPolygon polygon;
    CVector3 effectPosition;
    ContactEffectStyle style;
    struct Shared_Particle *projectile;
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
        default:
            corners[0] = &vertices[0]; corners[1] = &vertices[1];
            corners[2] = &vertices[2]; corners[3] = &vertices[3];
            Graphu64_SubtractVectors(&normal, &vertices[3], &vertices[7]); break;
        }
        denominator = (normal.x * ray->velocity.x + normal.y * ray->velocity.y + normal.z * ray->velocity.z);
        if (denominator == 0.0f) continue;
        Graphu64_SubtractVectors(&delta, origin, corners[0]);
        distance = (delta.x * normal.x + delta.y * normal.y + delta.z * normal.z);
        if (distance == 0.0f) continue;
        fraction = -distance / denominator;
        if (!(fraction < ray->blend)) continue;
        hit.x = origin->x + fraction * ray->velocity.x;
        hit.y = origin->y + fraction * ray->velocity.y;
        hit.z = origin->z + fraction * ray->velocity.z;
        inside = 1;
        for (i = 0; i < 4; i++) {
            next = i == 3 ? 0 : i + 1;
            current = corners[i];
            Graphu64_SubtractVectors(&edge, corners[next], current);
            Graphu64_SubtractVectors(&offset, &hit, current);
            if ((edge.x * offset.x + edge.y * offset.y + edge.z * offset.z) < 0.0f) { inside = 0; break; }
        }
        if (!inside) continue;
        if (InstHdr_UsesDefaultDefinitionHandling((LevelActor *)actor)) polygon.kind = (u8)ray->motionSettings->WallBehavior;
        else polygon.kind = (u8)ray->motionSettings->InstanceBehavior;
        polygon.type = 8;
        polygon.response = ray->motionSettings->GroundFriction;
        polygon.count = 0; polygon.flags = 0;
        polygon.normal = normal; polygon.valid = 1; polygon.point = *corners[0];
        if (!CCollision_TestSegmentPolygon(ray, &polygon, 1)) continue;
        ray->hitActor = (LevelActor *)actor;
        ray->blockValue = index;
        if (transform) __builtin_memcpy(&ray->block10C, transform, sizeof(ray->block10C));
        found = 1;
        if (((LevelActor *)(ray->actor))->kind != 2) continue;
        projectile = (struct Shared_Particle *)(ray->actor);
        if (projectile->inst.type != 1044 && projectile->inst.type != 1069) continue;
        if (projectile->owner == actor) {
            Player_ReleaseObjectHandles(((struct ItemsHandleOwner *)(actor->behavior.animation)));
            projectile->life = (s16)found;
            return 0;
        }
        if (projectile->lastHit == actor) continue;
        projectile->lastHit = actor;
        projectile->target = 0;
        Graphu64_InterpolateVector(&effectPosition, ray->blend, &projectile->inst.pos, &ray->end);
        style.kind = 5; style.flags = 0x2300; style.mode = 5;
        /* The cartridge truncates each speed to a word and stores its low byte. Most speeds do not fit a signed byte. */
        style.red = (s8)(s32)projectile->inst.velocity.x;
        style.green = (s8)(s32)projectile->inst.velocity.y;
        style.blue = (s8)(s32)projectile->inst.velocity.z;
        Events_DeliverContactEffect(actor, projectile, 2, -1, effectPosition, style);
        if (*((s32 *)(actor->definition)) == 11 && projectile->inst.type == 1069) {
            Particle_GetEffectResource(projectile);
            Player_AddSlowMotion(actor, 2.0f);
        }
    }
    return found;
}

/* 8023F740.CPP */
/* Tests a ray against an actor's collision boxes: an animated actor tests each of its parts in its
 * part mask whose bone sphere overlaps the ray bounds and is hit by the ray, enlarging the parts of
 * driven vehicles; other actors test the box of their shape bank resource, or their own box. */

s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out);

void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variantIndex);

void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);

void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);

void Graphu64_TransformPoints(f32 *m, f32 *in, f32 *out, u32 count);

void Cache_UnlockResource(void *cache, CacheResourceNode *resource);

/** Writes the eight corners of a box that lies along the axes. */
static void box_corners(const Box *own, CVector3 corner[8]) {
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

/** Traces a ray against the boxes of a pack boss. @return True for a boss, which has no other boxes. */
static bool trace_boss(ActorMotion *ray, LevelActor *actor, CVector3 *origin) {
    CVector3 vertices[8];
    Box parts[BOSS_MATCH_BOXES];
    const int count = BossMatch_Boxes(actor, parts);
    for (int i = 0; i < count; i++) {
        box_corners(&parts[i], vertices);
        CInstanceCollision_TestBoxFaces(ray, actor, origin, vertices, 0, -1);
    }
    return count != 0;
}

/** Tells whether the parts of an actor are taken half as large again for this ray. */
static bool widens(const ActorMotion *ray, const LevelActor *actor) {
    const s32 kind = *((const s32 *)(actor->definition));
    const bool body = kind == 1 || kind == 4;
    return body && (ray->motionSettings->dwFlags & 0x20000u) != 0;
}

void CInstanceCollision_TraceActorBounds(ActorMotion *ray, LevelActor *actor, CVector3 *origin) {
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
    BoxContactPartTable *table;
    BoxContactTransform *part;
    f32 *extent;
    f32 size;
    f32 big;
    f32 radius;
    s32 i;
    PackedMatrixWords *bone;

    if (trace_boss(ray, actor, origin)) {
        return;
    }
    driven = widens(ray, actor);
    if (((uintptr_t)(actor->alternateAnimationMatrices))!= 0) {
#line 168
        resource = Gobjinst_RequestAnimatedModelVariant(actor, actor->team);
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
        table = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*(void **)resource));
        if (table == 0) {
            Cache_UnlockResource(0, (CacheResourceNode *)resource);
            return;
        }
#line 181
        count = table->count;
        for (i = 0; i < count; i++) {
            part = (BoxContactTransform *)((char *)table + (i * table->stride + 8));
            if (!(part->mask & (u32)actor->behavior.handle)) {
                continue;
            }
            /* lh 0x18/0x1A/0x1C: the integer halves of elements 12, 13 (word 6, high then low) and 14 (word 7, high) */
            bone = &((struct PackedMatrixWords *)(actor->alternateAnimationMatrices))[i];
#line 197
            center.x = (s16)(bone->upper[6] >> 16u);
            center.y = (s16)bone->upper[6];
            center.z = (s16)(bone->upper[7] >> 16u);
            radius = part->radius * size + 1.0f;
            if (driven) {
                radius *= 1.5f;
            }
            box.min.x = center.x - radius;
            box.min.y = center.y - radius;
            box.min.z = center.z - radius;
            box.max.x = center.x + radius;
            box.max.y = center.y + radius;
            box.max.z = center.z + radius;
            if (ray->boundsMin.x < box.max.x && box.min.x < ray->boundsMax.x && ray->boundsMin.z < box.max.z &&
                box.min.z < ray->boundsMax.z && ray->boundsMin.y < box.max.y && box.min.y < ray->boundsMax.y &&
                CCollision_IntersectSegmentBox(ray, &box, &t)) {
                Graphu64_ConvertMatrixToFloat(matrix, &((struct PackedMatrixWords *)(actor->alternateAnimationMatrices))[i]);
#line 214
                if (driven) {
                    ScaleMatrixLocal(matrix, 1.5f, 1.5f, 1.5f);
                }
                Graphu64_TransformPoints(matrix, part->corners, vertices, 8);
                CInstanceCollision_TestBoxFaces(ray, actor, origin, vertices, part, i);
            }
        }
        Cache_UnlockResource(0, (CacheResourceNode *)resource);
        return;
    }
    shape = (void **)Cache_RequestResource(0, actor->resource, actor->resource, actor->resourceFlags, 4, 0, 0, "anim object info", 1);
    if (shape != 0) {
        extent = GetPackSection(((void *)(*(void **)shape)), 0);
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
        Cache_UnlockResource(0, (CacheResourceNode *)shape);
    } else {
        box_corners(&actor->bounds, vertices);
    }
    CInstanceCollision_TestBoxFaces(ray, actor, origin, vertices, 0, -1);
}

/* Collect overlapping actors, sort their contact distances, and dispatch each contact within range. */
typedef struct SortedCandidate { void *object; f32 distance; } SortedCandidate;
extern char CInstanceCollision_SwapSortedContacts[], CInstanceCollision_CompareSortedContacts[];
#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
extern void CInstanceCollision_BuildSweepQuery(void *, void *);
void InstCol_ProcessEntityContacts(ActorMotion *self) {
    CCollisionInfo2_t *state = self->motionSettings;
    u8 scratch[48];
    SortedCandidate list[32];
    SortedCandidate *entry;
    CVector3 *ownerPosition;
    LevelActor *owner;
    Shared_World *world;
    LevelActor *candidate;
    s32 total;
    s32 count;
    s32 i, contactIndex;
    s32 kind;
    f32 distance;
    if (state->InstanceBehavior == 0 || !(state->dwFlags & 0x10000u)) {
        return;
    }
    entry = list;
    count = i = 0;
    owner = (LevelActor *)(self->actor);
    ownerPosition = &owner->position0;
    world = &g_world;
    total = world->moverCount;
    for (; i < total; i++) {
        if (count >= 32) break;
        candidate = ((LevelActor *)(world->movers[i]));
#line 337
        if (owner == candidate) {
            continue;
        }
        if (state->InstanceBehavior == 7 && g_collisionCurrentActor->actor == (void *)candidate) {
            continue;
        }
        if ((state->dwFlags & 0x8000u) && candidate->type == 1615) {
            continue;
        }
        if (owner->kind == 2 && ((struct Shared_Particle *)(self->actor))->owner == candidate) {
            if ((u32)((struct Shared_Particle *)(self->actor))->desc->flags & 0x40u) {
                continue;
            }
            kind = *((s32 *)(candidate->definition));
#line 351
            if (kind == 1 || kind == 4) {
                continue;
            }
        }
        if (!(self->boundsMax.x > candidate->bounds.min.x)) continue;
        if (!(self->boundsMin.x < candidate->bounds.max.x)) continue;
        if (!(self->boundsMax.z > candidate->bounds.min.z)) continue;
        if (!(self->boundsMin.z < candidate->bounds.max.z)) continue;
        if (!(self->boundsMax.y > candidate->bounds.min.y)) continue;
        if (!(self->boundsMin.y < candidate->bounds.max.y)) continue;
        if (CCollision_IntersectSegmentBox(self, &candidate->bounds, &distance) != 0) {
            ((entry->object) = (candidate));
            entry->distance = distance;
            count++;
            entry++;
        }
    }
    if (count == 0) {
        return;
    }
    PpDecom_QuickSortRecords(list, count, sizeof list[0], CRenderSortRecord_CompareDepth, CRenderSortRecord_Swap);
    entry = list;
    for (contactIndex = 0; contactIndex < count; contactIndex++, entry++) {
        if (!(entry->distance < self->blend)) {
            return;
        }
        candidate = ((LevelActor *)(entry->object));
        if (((u32)candidate->flags & 0x300000u) &&g_gameSettings.local == 0) {
            CInstanceCollision_BuildSweepQuery(self, (f32 *)scratch);
            Instcol_TestEntityContact(self, scratch, candidate);
        } else {
            CInstanceCollision_TraceActorBounds(self, (LevelActor *)candidate, ownerPosition);
        }
    }
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
