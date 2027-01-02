#include "ANIM/INSTCOL_PROCESSENTITYCONTACTS.H"
struct LevelActor;
struct SharedPlayer;
extern void CRenderSortRecord_Swap(void *, void *);
extern int CRenderSortRecord_CompareDepth(void *, void *);
extern void Instcol_TestEntityContact(void *, void *, void *);
extern int InstHdr_UsesDefaultDefinitionHandling(struct LevelActor *source);
#include "COMMON/BOX_CONTACT.H"
#include "motech/sweep.h"
#include "PORT/GAME_FAIL.H"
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

/* 8023EEF0_3.CPP */
s32 CCollision_TestSegmentPolygon(ActorMotion *ray, BoxContactPolygon *poly, s32 keep);
void Player_ReleaseObjectHandles(struct SharedPlayer *);
void Graphu64_InterpolateVector(CVector3 *, f32, void *, void *);
void Events_DeliverContactEffect(void *, void *, s32, s32, CVector3, ContactEffectStyle);
void *Particle_GetEffectResource(void *);

/* A face of a box: its corners and the edge between two corners that is its normal. */
typedef struct BoxFace {
    u8 corners[4];
    u8 from;
    u8 to;
} BoxFace;

static const BoxFace k_boxFaces[6] = {
    {{7, 6, 5, 4}, 4, 0}, {{4, 5, 1, 0}, 0, 3}, {{7, 4, 0, 3}, 3, 2},
    {{6, 7, 3, 2}, 2, 1}, {{5, 6, 2, 1}, 1, 0}, {{0, 1, 2, 3}, 3, 7},
};

/* Whether the path of a ray crosses a face nearer than the contact it holds. Gives the corners and the normal. */
static bool crosses_face(const ActorMotion *ray, CVector3 *origin, CVector3 *vertices, const BoxFace *face,
                         CVector3 **corners, CVector3 *normal) {
    CVector3 delta, hit, edge, offset;

    for (s32 i = 0; i < 4; i++) {
        corners[i] = &vertices[face->corners[i]];
    }
    Graphu64_SubtractVectors(normal, &vertices[face->from], &vertices[face->to]);
    const f32 denominator = (normal->x * ray->velocity.x + normal->y * ray->velocity.y + normal->z * ray->velocity.z);
    if (denominator == 0.0f) return false;
    Graphu64_SubtractVectors(&delta, origin, corners[0]);
    const f32 distance = (delta.x * normal->x + delta.y * normal->y + delta.z * normal->z);
    if (distance == 0.0f) return false;
    const f32 fraction = -distance / denominator;
    if (!(fraction < ray->blend)) return false;
    hit.x = origin->x + fraction * ray->velocity.x;
    hit.y = origin->y + fraction * ray->velocity.y;
    hit.z = origin->z + fraction * ray->velocity.z;
    for (s32 i = 0; i < 4; i++) {
        CVector3 *current = corners[i];
        Graphu64_SubtractVectors(&edge, corners[(i + 1) % 4], current);
        Graphu64_SubtractVectors(&offset, &hit, current);
        if ((edge.x * offset.x + edge.y * offset.y + edge.z * offset.z) < 0.0f) return false;
    }
    return true;
}

/* A boomerang that hits an actor: its own thrower takes it back, and any other takes the hit of its blade once.
 * Tells whether the thrower took it. */
static bool strike_boomerang(ActorMotion *ray, LevelActor *actor) {
    CVector3 effectPosition;
    ContactEffectStyle style;

    if (((LevelActor *)(ray->actor))->kind != 2) return false;
    struct Shared_Particle *projectile = (struct Shared_Particle *)(void *)(ray->actor);
    if (projectile->inst.type != 1044 && projectile->inst.type != 1069) return false;
    if (projectile->owner == actor) {
        Player_ReleaseObjectHandles((struct SharedPlayer *)actor->behavior.animation);
        projectile->life = 1;
        return true;
    }
    if (projectile->lastHit == actor) return false;
    projectile->lastHit = actor;
    projectile->target = 0;
    Graphu64_InterpolateVector(&effectPosition, ray->blend, &projectile->inst.pos, &ray->end);
    style.kind = 5; style.flags = 0x2300; style.mode = 5;
    /* The cartridge truncates each speed to a word and stores its low byte. Most speeds do not fit a signed byte. */
    style.red = (s8)(s32)projectile->inst.velocity.x;
    style.green = (s8)(s32)projectile->inst.velocity.y;
    style.blue = (s8)(s32)projectile->inst.velocity.z;
    Events_DeliverContactEffect(actor, projectile, 2, -1, effectPosition, style);
    /* A chicken wears a fighter definition and is no player, so only a player's actor is slowed. */
    if (*((s32 *)(actor->definition)) == 11 && ((u32)actor->flags & 0x300000U) != 0U && projectile->inst.type == 1069) {
        Particle_GetEffectResource(projectile);
        Player_AddSlowMotion(actor, 2.0f);
    }
    return false;
}

s32 CInstanceCollision_TestBoxFaces(ActorMotion *ray, LevelActor *actor, CVector3 *origin,
                    CVector3 *vertices, BoxContactTransform *transform, s32 index) {
    CVector3 *corners[4];
    CVector3 normal;
    BoxContactPolygon polygon;
    s32 found = 0;

    __builtin_memset(&polygon, 0, sizeof(polygon));
    for (s32 face = 0; face < 6; face++) {
        if (!crosses_face(ray, origin, vertices, &k_boxFaces[face], corners, &normal)) continue;
        if (InstHdr_UsesDefaultDefinitionHandling((struct LevelActor *)(LevelActor *)actor)) polygon.kind = (u8)ray->motionSettings->WallBehavior;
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
        if (strike_boomerang(ray, actor)) return 0;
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

/** Tells whether the parts of an actor are taken half as large again for this ray. */
static bool widens(const ActorMotion *ray, const LevelActor *actor) {
    const s32 kind = *((const s32 *)(actor->definition));
    const bool body = kind == 1 || kind == 4;
    return body && (ray->motionSettings->dwFlags & 0x20000u) != 0;
}

static bool spans_meet(f32 low, f32 high, f32 otherLow, f32 otherHigh) {
    return low < otherHigh && otherLow < high;
}

static bool ray_reaches_box(const ActorMotion *ray, const Box *box) {
    const bool across = spans_meet(box->min.x, box->max.x, ray->boundsMin.x, ray->boundsMax.x) &&
                        spans_meet(box->min.z, box->max.z, ray->boundsMin.z, ray->boundsMax.z);
    return across && spans_meet(box->min.y, box->max.y, ray->boundsMin.y, ray->boundsMax.y);
}

/* Tests the box of one part of an animated actor, found by the sphere round its bone. */
static void trace_part(ActorMotion *ray, LevelActor *actor, CVector3 *origin, BoxContactTransform *part, s32 index,
                       f32 size) {
    CVector3 vertices[8];
    CVector3 center;
    f32 matrix[4][4];
    Box box;
    f32 t;
    const bool driven = widens(ray, actor);
    /* lh 0x18/0x1A/0x1C: the integer halves of elements 12, 13 (word 6, high then low) and 14 (word 7, high) */
    PackedMatrixWords *bone = &((struct PackedMatrixWords *)(actor->alternateAnimationMatrices))[index];

    center.x = (s16)(bone->upper[6] >> 16u);
    center.y = (s16)bone->upper[6];
    center.z = (s16)(bone->upper[7] >> 16u);
    f32 radius = part->radius * size + 1.0f;
    if (driven) {
        radius *= 1.5f;
    }
    box.min.x = center.x - radius;
    box.min.y = center.y - radius;
    box.min.z = center.z - radius;
    box.max.x = center.x + radius;
    box.max.y = center.y + radius;
    box.max.z = center.z + radius;
    if (!ray_reaches_box(ray, &box) || !CCollision_IntersectSegmentBox(ray, &box, &t)) {
        return;
    }
    Graphu64_ConvertMatrixToFloat((f32 *)matrix, bone);
    if (driven) {
        ScaleMatrixLocal(matrix, 1.5f, 1.5f, 1.5f);
    }
    Graphu64_TransformPoints((f32 *)matrix, (f32 *)part->corners, (f32 *)vertices, 8);
    CInstanceCollision_TestBoxFaces(ray, actor, origin, vertices, part, index);
}

/* Tests each part of an animated actor that its part mask shows. */
static void trace_parts(ActorMotion *ray, LevelActor *actor, CVector3 *origin, void **resource) {
    f32 big = actor->scale.y;
    if (!(actor->scale.x <= big)) {
        big = actor->scale.x;
    }
    f32 size = actor->scale.z;
    if (!(big <= size)) {
        size = big;
    }
    BoxContactPartTable *table = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*(void **)resource));
    if (table == 0) {
        return;
    }
    const s32 count = table->count;
    for (s32 i = 0; i < count; i++) {
        BoxContactTransform *part = (BoxContactTransform *)(void *)((char *)table + (i * table->stride + 8));
        if (part->mask & (u32)actor->behavior.handle) {
            trace_part(ray, actor, origin, part, i, size);
        }
    }
}

/* The corners of the box of an actor's shape bank resource, or of its own box when the shape is not loaded. */
static void shape_corners(LevelActor *actor, CVector3 vertices[8]) {
    CVector3 corners[8];
    void **shape = (void **)Cache_RequestResource(0, (u32)actor->resource, (u32)actor->resource, (u32)actor->resourceFlags, 4, 0, 0, "anim object info", 1);

    if (shape == 0) {
        box_corners(&actor->bounds, vertices);
        return;
    }
    const f32 *extent = GetPackSection(((void *)(*(void **)shape)), 0);
    const Box own = {.min = {extent[0], extent[1], extent[2]}, .max = {extent[3], extent[4], extent[5]}};
    box_corners(&own, corners);
    Graphu64_TransformPoints(actor->transform, (f32 *)corners, (f32 *)vertices, 8);
    Cache_UnlockResource(0, (CacheResourceNode *)shape);
}

void CInstanceCollision_TraceActorBounds(ActorMotion *ray, LevelActor *actor, CVector3 *origin) {
    CVector3 vertices[8];
    void **resource = 0;

    if (((uintptr_t)(actor->alternateAnimationMatrices)) != 0) {
        resource = Gobjinst_RequestAnimatedModelVariant(actor, actor->team);
    }
    if (resource != 0) {
        trace_parts(ray, actor, origin, resource);
        Cache_UnlockResource(0, (CacheResourceNode *)resource);
        return;
    }
    shape_corners(actor, vertices);
    CInstanceCollision_TestBoxFaces(ray, actor, origin, vertices, 0, -1);
}

/* Collect overlapping actors, sort their contact distances, and dispatch each contact within range. */
extern char CInstanceCollision_SwapSortedContacts[], CInstanceCollision_CompareSortedContacts[];
#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
extern void CInstanceCollision_BuildSweepQuery(void *, void *);
/* A projectile passes its shooter when it is told to, or when the shooter is a fighter. */
static bool passes_shooter(const ActorMotion *self, const LevelActor *owner, const LevelActor *candidate) {
    if (owner->kind != 2 || ((const struct Shared_Particle *)(const void *)(self->actor))->owner != candidate) {
        return false;
    }
    if ((u32)((const struct Shared_Particle *)(const void *)(self->actor))->desc->flags & 0x40u) {
        return true;
    }
    const s32 kind = *((const s32 *)(candidate->definition));
    return kind == 1 || kind == 4;
}

/* Whether the kind of contact of a mover leaves an actor out. */
static bool passes_actor(const ActorMotion *self, const LevelActor *owner, const LevelActor *candidate) {
    const CCollisionInfo2_t *state = self->motionSettings;

    if (owner == candidate) {
        return true;
    }
    if (state->InstanceBehavior == 7 && g_collisionCurrentActor->actor == (const void *)candidate) {
        return true;
    }
    if ((state->dwFlags & 0x8000u) && candidate->type == 1615) {
        return true;
    }
    return passes_shooter(self, owner, candidate);
}

/* Lists the movers the path of the ray enters, each with the part of the path where it does. */
static void gather_contacts(ActorMotion *self, MoTechSweepHits *list) {
    const LevelActor *owner = (const LevelActor *)(self->actor);
    Shared_World *world = &g_world;
    const s32 total = world->moverCount;
    f32 distance;

    for (s32 i = 0; i < total; i++) {
        LevelActor *candidate = ((LevelActor *)(world->movers[i]));
        if (passes_actor(self, owner, candidate) || !ray_reaches_box(self, &candidate->bounds)) {
            continue;
        }
        if (CCollision_IntersectSegmentBox(self, &candidate->bounds, &distance) != 0 && !motech_sweep_hits_add(list, candidate, distance)) {
            // invariant: the few bytes that a hit takes are always there
            G_Fatal("no memory to trace %zu actors", list->count);
        }
    }
}

/* Tests the actors on the path, nearest first, until one lies past the nearest contact. */
static void trace_contacts(ActorMotion *self, const MoTechSweepHits *list) {
    f32 scratch[12];
    CVector3 *ownerPosition = &((LevelActor *)(self->actor))->position0;

    PpDecom_QuickSortRecords((char *)list->items, (u32)list->count, sizeof list->items[0], CRenderSortRecord_CompareDepth, CRenderSortRecord_Swap);
    for (size_t i = 0; i < list->count; i++) {
        if (!(list->items[i].at < self->blend)) {
            return;
        }
        LevelActor *candidate = ((LevelActor *)(list->items[i].object));
        if (((u32)candidate->flags & 0x300000u) && g_gameSettings.local == 0) {
            CInstanceCollision_BuildSweepQuery(self, scratch);
            Instcol_TestEntityContact(self, scratch, candidate);
        } else {
            CInstanceCollision_TraceActorBounds(self, candidate, ownerPosition);
        }
    }
}

void InstCol_ProcessEntityContacts(ActorMotion *self) {
    const CCollisionInfo2_t *state = self->motionSettings;
    MoTechSweepHits list; /* of this call alone: a contact can start a sweep of its own */

    if (state->InstanceBehavior == 0 || !(state->dwFlags & 0x10000u)) {
        return;
    }
    motech_sweep_hits_start(&list);
    gather_contacts(self, &list);
    if (list.count != 0) {
        trace_contacts(self, &list);
    }
    motech_sweep_hits_end(&list);
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
