#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RENDERSORTRECORD.H"
#include "TYPES.H"
#include "ENGINE/UNICOL/INSTCOL/INSTCOL.H"

extern f32 Gobjinst_GetActorRadius(void *);
extern f32 InstHdr_GetActorBaseOffset(void *);
extern f32 Gobjinst_GetActorHeight(void *);
extern void CPlatformCollision_ProcessRiderMotion(void *, void *);
extern void CPlatformCollision_TraceShape(void *, void *);
extern s32 Pickup_CanCollect(void *, void *);
extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);
extern s32 CCollision_TestSegmentPolygon(void *, void *, s32);
extern s32 CCollision_TestRayCylinder(void *, CVector3 *, f32, f32, f32, s32, void *, s32);
/* Hand C from us-rev1 8023EEF0..8023F42C.
 * The query is read-only (0x30 bytes); contact storage is local (0xDC).
 * Floor/ceiling crossings use opposite signed height tests. Their normal
 * constants are -1/+1 in all five ROMs (us-rev1 ROM 0xC93D0/0xC93D4). */
static inline f32 Anim_GetContactRadius(struct Query *sweep, f32 actorRadius) {
    return sweep->radius + actorRadius;
}

static inline s32 Anim_GetSurfaceKind(LevelActor *entity) {
    if ((u32)((struct ActorDefinitionHeader *)(entity->definition))->gate & 0x80u) return 2;
#line 29
    return 7;
}

static bool is_platform(const LevelActor *actor) {
    return actor->kind == 1 && ((const struct ActorDefinitionFlagsView *)(actor->definition))->kind == 2;
}

/* A platform moves its riders or is traced by its own shape. Tells whether it was one of the two. */
static bool platform_contact(ActorMotion *motion, LevelActor *owner, LevelActor *entity) {
    if (is_platform(owner)) {
        if (entity->kind == owner->kind) {
            CPlatformCollision_ProcessRiderMotion(motion, entity);
        }
        return true;
    }
    if (is_platform(entity)) {
        if (owner->kind == entity->kind) {
            CPlatformCollision_TraceShape(motion, entity);
        }
        return true;
    }
    return false;
}

/* The round face that closes a cylinder at one end. */
typedef struct CylinderCap {
    f32 time;
    CVector3 centre;
    f32 radius;
    s32 kind;
    f32 normalY;
} CylinderCap;

/* Takes the contact with a cap when the mover crosses it within the circle. */
static void test_cap(ActorMotion *motion, LevelActor *owner, BoxContactPolygon *contact, CylinderCap cap) {
    CVector3 point;

    if (!(cap.time < motion->blend)) {
        return;
    }
    Graphu64_InterpolateVector(&point, cap.time, &owner->position0, &motion->end);
    const f32 deltaX = cap.centre.x - point.x;
    const f32 deltaZ = cap.centre.z - point.z;
    if (!(deltaX * deltaX + deltaZ * deltaZ < cap.radius * cap.radius)) {
        return;
    }
    contact->kind = cap.kind;
    contact->point = point;
    contact->normal.x = 0.0f;
    contact->normal.z = 0.0f;
    contact->normal.y = cap.normalY;
    CCollision_TestSegmentPolygon(motion, contact, 1);
}

/* Tests the underside and the top of an entity a falling or rising mover crosses. */
static void test_caps(ActorMotion *motion, const struct Query *sweep, LevelActor *entity, BoxContactPolygon *contact,
                      f32 radius, f32 bottom, f32 top) {
    LevelActor *owner = ((LevelActor *)(motion->actor));
    const CCollisionInfo2_t *surface = motion->motionSettings;
    CylinderCap cap = {.centre = entity->position0, .radius = radius};

    if (sweep->flag == 0 || motion->velocity.y == 0.0f) {
        return;
    }
    if (sweep->top1 <= bottom && bottom < sweep->top2) {
        cap.time = (bottom - sweep->top1) / motion->velocity.y;
        cap.kind = 7;
        cap.normalY = -1.0f;
        test_cap(motion, owner, contact, cap);
    }
    if (top <= sweep->bottom1 && sweep->bottom2 < top) {
        cap.time = (top - sweep->bottom1) / motion->velocity.y;
        cap.kind = surface->InstanceBehavior == 1 ? (u8)surface->InstanceBehavior : Anim_GetSurfaceKind(entity);
        cap.normalY = 1.0f;
        test_cap(motion, owner, contact, cap);
    }
}

/* A pickup the mover already stands in gives a contact at the start of its motion. */
static void touch_pickup(ActorMotion *motion, const LevelActor *entity, BoxContactPolygon *contact, f32 radius) {
    const LevelActor *owner = ((const LevelActor *)(motion->actor));
    const f32 deltaX = entity->position0.x - owner->position0.x;
    const f32 deltaZ = entity->position0.z - owner->position0.z;

    if (!(deltaX * deltaX + deltaZ * deltaZ < radius * radius)) {
        return;
    }
    contact->t = 0.0f;
    contact->normal.x = 0.0f;
    contact->normal.y = 0.0f;
    contact->normal.z = 0.0f;
    contact->hit = motion->start;
    ActorMotion_StoreNearestBoxContact(motion, contact);
}

static bool spans_meet(f32 low, f32 high, f32 otherLow, f32 otherHigh) {
    return low < otherHigh && otherLow < high;
}

void Instcol_TestEntityContact(ActorMotion *motion, struct Query *sweep, LevelActor *entity) {
    BoxContactPolygon contact;
    s32 special = 0;
    f32 radius = Gobjinst_GetActorRadius(entity);
    const f32 entityX = entity->position0.x;
    const f32 entityZ = entity->position0.z;

    if (!spans_meet(entityX - radius, entityX + radius, sweep->minX, sweep->maxX) ||
        !spans_meet(entityZ - radius, entityZ + radius, sweep->minZ, sweep->maxZ)) {
        return;
    }
    LevelActor *owner = ((LevelActor *)(motion->actor));
    const CCollisionInfo2_t *surface = motion->motionSettings;
    if (platform_contact(motion, owner, entity)) {
        return;
    }
    if (entity->kind == 3) {
        if (Pickup_CanCollect(entity, owner) == 0) {
            return;
        }
        special = 1;
    }
    __builtin_memset(&contact, 0, sizeof(contact));
    contact.type = 7;
    contact.response = 0.0f;
    contact.count = 0;
    contact.flags = 0;
    contact.valid = 1;
    contact.actor = entity;
    contact.index = -1;
    const f32 bottom = entity->position0.y + InstHdr_GetActorBaseOffset(entity);
    const f32 top = Gobjinst_GetActorHeight(entity) + bottom;
    radius = Anim_GetContactRadius(sweep, radius);
    test_caps(motion, sweep, entity, &contact, radius, bottom, top);
    contact.kind = special != 0 ? 7 : (u8)surface->InstanceBehavior;
    CCollision_TestRayCylinder(motion, &entity->position0, radius,
                    top - sweep->bottom, bottom - sweep->top, 1, &contact, 1);
    const bool untouched = special != 0 && motion->hitActor != entity;
    const bool level = sweep->bottom1 <= top && bottom < sweep->top1;
    if (untouched && level) {
        touch_pickup(motion, entity, &contact, radius);
    }
}

typedef struct Query Query;
/* Queries the registered entities an object may collide with: when the object's shape is enabled and is
 * not the null shape, a query holds the object's radius, its vertical span and that span offset by the
 * shape heights at 0x48 and 0x54, its horizontal bounds widened by the radius and the shape's 0x400 flag;
 * then Instcol_TestEntityContact is run for every entity other than the object itself, except type 1 entities without
 * a body at 0x174 when the shape is flagged 1 and type 3 entities when the shape is not flagged 0x20. */

extern void Instcol_TestEntityContact(ActorMotion *, Query *, LevelActor *);

void CInstanceCollision_TraceInteractiveActors(ActorMotion *obj) {
    Query query;
    Query *q;
    CCollisionInfo2_t *shape;
    void *self;
    s32 count;
    s32 i;
    u8 *entity;
    Shared_World *table;
    f32 radius;
    f32 bound;

    shape = obj->motionSettings;
    if (shape->InstanceBehavior == 0 || shape == (void *)&g_collisionSurfaceExcludedFromTrace) {
        return;
    }
    table = &g_world;
    q = &query;
    radius = obj->radius;
    self = ((void *)(obj->actor));
#line 185
    q->radius = radius;
    count = table->interactiveCount;
    q->flag = (s32)(shape->dwFlags & 0x400u);
    q->bottom = obj->bottom;
    q->top = q->bottom + obj->height;
    q->bottom1 = obj->start.y + q->bottom;
    q->top1 = obj->start.y + q->top;
    q->bottom2 = obj->end.y + q->bottom;
    q->top2 = obj->end.y + q->top;
    bound = obj->end.x;
    if (!(bound <= obj->start.x)) {
        bound = obj->start.x;
    }
    q->minX = bound - radius;
    bound = obj->end.x;
    if (!(obj->start.x <= bound)) {
        bound = obj->start.x;
    }
    q->maxX = bound + radius;
    bound = obj->end.z;
    if (!(bound <= obj->start.z)) {
        bound = obj->start.z;
    }
    q->minZ = bound - radius;
    bound = obj->end.z;
    if (!(obj->start.z <= bound)) {
        bound = obj->start.z;
    }
    q->maxZ = bound + radius;
    for (i = 0; i < count; i++) {
        entity = ((u8 *)(table->interactive[i]));
#line 216
        if (entity == self) {
            continue;
        }
        switch (*entity) {
        case 2:
            break;
        case 1:
            if ((shape->dwFlags & 1u) && ((LevelActor *)(void *)entity)->behavior.health == 0) {
                continue;
            }
            break;
        case 3:
            if (!(shape->dwFlags & 0x20u)) {
                continue;
            }
            break;
        default:
            break;
        }
        Instcol_TestEntityContact(obj, &query, (LevelActor *)(void *)entity);
    }
}

void CInstanceCollision_BuildSweepQuery(ActorMotion *motion, f32 *queryStorage)
{
  f32 *height;
  f32 bottomOffset;
  f32 value;
  u32 *surfaceFlags;
  f32 bound;
  surfaceFlags = &motion->motionSettings->dwFlags;
  ((Query *)queryStorage)->radius = motion->radius;
  ((Query *)queryStorage)->flag = (s32)((*surfaceFlags) & 0x400u);
  bottomOffset = motion->bottom;
  ((Query *)queryStorage)->bottom = bottomOffset;
  height = &motion->height;
  ((Query *)queryStorage)->top = bottomOffset + (*height);
  ((Query *)queryStorage)->bottom1 = (motion->start.y) + ((Query *)queryStorage)->bottom;
  ((Query *)queryStorage)->top1 = (motion->start.y) + ((Query *)queryStorage)->top;
  ((Query *)queryStorage)->bottom2 = (motion->end.y) + ((Query *)queryStorage)->bottom;
  ((Query *)queryStorage)->top2 = (motion->end.y) + ((Query *)queryStorage)->top;
  value = motion->end.x;
  bound = motion->start.x;
  if (!(value <= bound))
  {
    value = bound;
  }
  ((Query *)queryStorage)->minX = value - ((Query *)queryStorage)->radius;
  value = motion->end.x;
  bound = motion->start.x;
  if (!(bound <= value))
  {
    value = bound;
  }
  ((Query *)queryStorage)->maxX = value + ((Query *)queryStorage)->radius;
  value = motion->end.z;
  bound = motion->start.z;
  if (!(value <= bound))
  {
    value = bound;
  }
  ((Query *)queryStorage)->minZ = value - ((Query *)queryStorage)->radius;
  value = motion->end.z;
  bound = motion->start.z;
  if (!(bound <= value))
  {
    value = bound;
  }
  ((Query *)queryStorage)->maxZ = value + ((Query *)queryStorage)->radius;
}


#if defined(VERSION_US)
const char s_InstcolTEosTText[8] =
    "_t\004.eosT";
#endif

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
const float k_InstcolEncodedWordsBlock3[2] = {
    1.0f, 1.0f,
};
#endif

#if defined(VERSION_EU)
unsigned int k_InstcolEncodedWordsBlock2[2] = {
    0x3463FFFF, 0x02A61021,
};
#endif

#if defined(VERSION_DE)
const unsigned int k_InstcolEncodedWordsBlock1[2] = {
    0x0023F858, 0x0023F880,
};
#endif
