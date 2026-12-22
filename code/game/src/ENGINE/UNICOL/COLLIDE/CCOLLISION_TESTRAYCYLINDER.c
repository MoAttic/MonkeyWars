#include <math.h>
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "TYPES.H"
#include "COMMON/BALLISTICPARAMS.H"

/* Tests a motion against a vertical cylinder: projects the center onto the motion's horizontal direction from its start,
 * finds the entry parameter from the radius, accepts it under the same rules as CCollision_TestSegmentPolygon, places the
 * hit with Graphu64_InterpolateVector and optionally rejects hits above the top or below the bottom; when kept, the
 * polygon record takes the hit as its point with a horizontal normal away from the center and becomes the
 * motion's nearest contact. Adapted from CCollision_TestSegmentPolygon with its static acceptance helper.
 */







extern f32 g_collisionSlackThresholdFactors_de[];


extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);


static inline s32 accepts(ActorMotion *ray, Polygon *poly) {
    if (poly->t <= 0.0f) {
        if (poly->kind == 7) {
            return 0;
        }
        if ((u32)(poly->type - 5) < 2) {
            return 0;
        }
        if (poly->t * ray->distance < -(g_collisionSlackThreshold * g_collisionSlackThresholdFactors_de[2])) {
            return 0;
        }
    }
    if (poly->t >= ray->blend) {
        return 0;
    }
    return 1;
}

extern void *g_collisionCurrentActor;

s32 CCollision_TestRayCylinder(ActorMotion *ray, CVector3 *center, f32 radius, f32 top, f32 bottom, s32 clip, Polygon *poly, s32 keep) {
    CVector3 delta;
    CVector3 dir;
    CVector3 perp;
    f32 len;
    f32 inv;
    f32 along;
    f32 disc;

    delta.x = center->x - ray->start.x;
    delta.z = center->z - ray->start.z;
    if (delta.x * ray->velocity.x + delta.z * ray->velocity.z < 0.0f) {
        return 0;
    }
    len = sqrtf(ray->velocity.x * ray->velocity.x + ray->velocity.z * ray->velocity.z);
    if (len == 0.0f) {
        return 0;
    }
    inv = g_collisionSlackThresholdFactors_de[1] / len;
    dir.x = ray->velocity.x * inv;
    dir.z = ray->velocity.z * inv;
    along = delta.x * dir.x + delta.z * dir.z;
    perp.x = delta.x - dir.x * along;
    perp.z = delta.z - dir.z * along;
    disc = radius * radius - (perp.x * perp.x + perp.z * perp.z);
    if (!(disc > 0.0f)) {
        return 0;
    }
    poly->t = (along - sqrtf(disc)) * inv;
    if (accepts(ray, poly) != 0) {
        Graphu64_InterpolateVector(&poly->hit, poly->t, &ray->start, &ray->end);
        if (clip != 0 && (poly->hit.y > top || poly->hit.y < bottom)) {
            return 0;
        }
        if (keep != 0) {
            poly->vertexCount = 1;
            poly->vertices[0] = poly->hit;
            poly->normal.x = poly->vertices[0].x - center->x;
            poly->normal.y = 0.0f;
            poly->normal.z = poly->vertices[0].z - center->z;
            ActorMotion_StoreNearestPolygon(ray, poly);
        }
        return 1;
    }
    return 0;
}

static inline Triple TripleBits(CVector3 vector) {
    Triple bits;
    _Static_assert(sizeof(bits) == sizeof(vector), "a triple carries the bits of a vector");
    __builtin_memcpy(&bits, &vector, sizeof(bits));
    return bits;
}

/* The model key the actor of a contact is placed in, 0 when the contact has no actor. */
static inline void *ContactActorModel(const ActorMotion *contact) {
    return contact->hitActor != 0 ? contact->hitActor->model : 0;
}

void CCollision_StoreContactResult(ActorMotion *contactInput) {
    CCollisionResults *results = g_collisionCurrentActor;
    {
        s32 type = contactInput->collisionState;
        s32 sw_type_value = type - 1;
        if ((unsigned int)sw_type_value > 8) {
            goto sw_type_default;
        }
        switch (sw_type_value) {
        case 0: goto sw_type_1;
        case 1: goto sw_type_1;
        case 2: goto sw_type_1;
        case 3: goto sw_type_1;
        case 4: goto sw_type_2;
        case 5: goto sw_type_6;
        case 6: goto sw_type_3;
        case 7: goto sw_type_4;
        case 8: goto sw_type_5;
        }
    }
    do {
    sw_type_1:
        results->instance0 = contactInput->hitActor;
        results->instanceValue4 = ContactActorModel(contactInput);
        results->vec8 = TripleBits(contactInput->interpolated);
        results->value = -1;
        break;
    sw_type_2:
        results->instanceValueC4 = ContactActorModel(contactInput);
        results->vecC8 = TripleBits(contactInput->interpolated);
        results->contactAuxValue = contactInput->contactAuxValue;
        break;
    sw_type_3:
        results->instance0 = contactInput->hitActor;
        results->instanceValue4 = contactInput->hitActor->model;
        results->vec8 = TripleBits(contactInput->interpolated);
        results->value = -1;
        break;
    sw_type_4:
        results->instance0 = contactInput->hitActor;
        results->instanceValue4 = contactInput->hitActor->model;
        results->vec8 = TripleBits(contactInput->interpolated);
        results->value = contactInput->blockValue;
        results->block18 = contactInput->block10C;
        break;
    sw_type_5:
        results->instance88 = contactInput->hitActor;
        results->instanceValue8C = contactInput->hitActor->model;
        results->vec90 = TripleBits(contactInput->interpolated);
        break;
    sw_type_6:
    sw_type_7:
    sw_type_8:
    sw_type_9:
        break;

    sw_type_default:;
    } while (0);
    results->vecF0 = TripleBits(contactInput->normal);
    results->vecE4 = TripleBits(contactInput->interpolated);
    results->typeFC = contactInput->collisionState;
    results->contactValue = contactInput->contactValue;
}

/* Stores a sweep range in a motion: the low bound, the second extent, the high bound and a fourth value, and
   the larger bound plus the pooled constant g_collisionCylinderRangeMargin. */

void CCollision_SetSweepRange(ActorMotion *range, f32 low, f32 count, f32 high, f32 extra) {
    f32 larger;

    range->radius = count;
    range->sweepExtentFirst = low;
    range->height = high;
    range->bottom = extra;
    larger = high;
    if (!(low <= high)) {
        larger = low;
    }
    range->sweepExtentLast = larger + g_collisionCylinderRangeMargin;
}

void CCollision_SetUniformSweepExtent(ActorMotion *motion, float extent) {
    motion->bottom = 0.0f;
    motion->sweepExtentFirst = extent;
    motion->radius = extent;
    motion->height = extent;
    motion->sweepExtentLast = extent;
}
