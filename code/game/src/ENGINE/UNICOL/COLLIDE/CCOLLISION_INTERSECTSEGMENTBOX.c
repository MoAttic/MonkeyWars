#include "include_asm.h"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/OUTPUT.H"
#include "COMMON/GRAPHICS_MATRIX_AND_VECTOR_MATH.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "ANIM/CCOLLISION_TESTSEGMENTDISK.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "ENGINE/UNICOL/COLLIDE/CCOLLISION_INTERSECTSEGMENTBOX.H"

/* 8023A284_26.CPP */
extern void Graphu64_InterpolateVector(CVector3 *,f32,void *,void *);

/* Draws the end of a move back from the surface it met by a small step. */
static void step_back(ActorMotion *a) {
    const f32 step=k_collisionRetreatStepBase_de*g_collisionRetreatStepScale;
    if (step<=a->distance && a->mode!=7) {
        f32 adjusted=a->blend-step/a->distance;
        a->blend=adjusted;
        Graphu64_InterpolateVector(&a->interpolated,adjusted,&a->start,&a->end);
    }
}

/* Lifts a move on the ground over a step it met, and tells whether there was one low enough. */
static bool climb_step(ActorMotion *a) {
    f32 highest, d;
    if(a->grounded==0 || a->collisionState!=3) return false;
    highest=a->contacts[0].y;
    for (s32 i=1; i<a->contactCount; i++) {
        const f32 point=a->contacts[i].y;
        if(highest<=point) highest=point;
    }
    d=highest-a->start.y;
    if(!(0.0f<d && d<=g_collisionMaximumStepHeight)) return false;
    a->interpolated=a->start; a->position=a->end; a->projectedOrientation=a->orientation;
    a->blend=0.0f;
    d+=g_collisionStepHeightClearance;
    a->interpolated.y+=d;
    a->position.y+=d;
    return true;
}

/* Settles the mode of a move: one of mode 6 slides on the ground and bounces off it, and a bounce too weak to go on
 * slides or stops. */
static void settle_mode(ActorMotion *a, const CCollisionInfo2_t *settings) {
    if(a->mode==6) { if(a->grounded==0)a->mode=3;else a->mode=2; }
    if(a->mode==3 && settings->BounceReturnEnergy<g_collisionMinimumBounceEnergy && a->distance<g_collisionMinimumBounceDistance) {
        s32 response=1;
        if(!(a->velocity.x*a->velocity.x+a->velocity.z*a->velocity.z<g_collisionMinimumSlideSpeedSquared))response=2;
        a->mode=response;
    }
}

/* Counts the hits a move may still take, up and down for a floor or a ceiling and level for the rest, and stops the axis
 * that has none left. Tells whether one of them still moves. */
static bool count_hit(ActorMotion *a) {
    const bool vertical=a->collisionState==1 || a->collisionState==2;
    if(vertical && a->verticalTicks!=0) a->verticalTicks--;
    if(!vertical && a->horizontalTicks!=0) a->horizontalTicks--;
    if(a->verticalTicks==0) a->velocity.y=0.0f;
    if(a->horizontalTicks==0) a->velocity.x=a->velocity.z=0.0f;
    return a->horizontalTicks!=0 || a->verticalTicks!=0;
}

/* Passes through a surface that is no obstacle, and swaps the material flags a crossing changes. */
static void pass_through(ActorMotion *a, bool active) {
    if(a->orientationActive!=0)a->projectedOrientation=a->orientation;
    if(active)a->position=a->end;
    if(a->transitionActive!=0) {
        if(a->collisionState==5){a->flags^=0x1000u;CCollision_UpdateMaterialFlags(a,(struct MotionContactResult *)(void *)&a->collisionState);}
        if(a->collisionState==6){a->flags^=0x4000u;CCollision_UpdateMaterialFlags(a,(struct MotionContactResult *)(void *)&a->collisionState);}
    }
}

/* Stops a move where it met the surface. */
static void stop_at_surface(ActorMotion *a, bool active) {
    if(a->orientationActive!=0){a->projectedOrientation.x=0.0f;a->projectedOrientation.y=0.0f;a->projectedOrientation.z=0.0f;}
    if(active)a->position=a->interpolated;
}

/* Ends a slide a small way off the surface it slides along. */
static void end_slide(ActorMotion *a, CVector3 *slide) {
    CVector3 gravity;
    Graphu64_AddVec3(&a->position,&a->interpolated,slide);
    Graphu64_ScaleVector(&gravity,&a->normal,k_collisionSurfaceOffsetScales[0]*g_collisionSurfaceGravityScale);
    Graphu64_AddVec3(&a->position,&a->position,&gravity);
}

/* The part of the move that is left after the hit. The base is the pooled 1 of the mode. */
static CVector3 remaining_move(ActorMotion *a, f32 base) {
    CVector3 remaining;
    const f32 remainingFraction=base-a->blend;
    Graphu64_ScaleVector(&remaining,&a->velocity,remainingFraction);
    return remaining;
}

static void bounce_off(ActorMotion *a, const CCollisionInfo2_t *settings, bool active) {
    const f32 scale=g_collisionBounceRemainingFractionBase;
    CVector3 rotation, remaining, bounce;
    if(a->orientationActive!=0) {
        Graphu64_ReflectVector(&rotation,&a->orientation,&a->normal,settings->BounceReturnEnergy);
        a->projectedOrientation=rotation;
        Graphu64_ScaleVector(&a->projectedOrientation,&a->projectedOrientation,g_collisionBounceOrientationDampingBase-a->damping);
    }
    if(!active)return;
    remaining=remaining_move(a,scale);
    Graphu64_ReflectVector(&bounce,&remaining,&a->normal,settings->BounceReturnEnergy);
    Graphu64_ScaleVector(&bounce,&bounce,scale-a->damping);
    Graphu64_AddVec3(&a->position,&a->interpolated,&bounce);
}

static void slide_along(ActorMotion *a, bool active) {
    const f32 scale=g_collisionSlideRemainingFractionBase;
    CVector3 rotation, remaining, slide;
    if(a->orientationActive!=0) {
        Graphu64_ProjectVectorOntoPlane(&rotation,&a->orientation,&a->normal);
        a->projectedOrientation=rotation;
        Graphu64_ScaleVector(&a->projectedOrientation,&a->projectedOrientation,g_collisionSlideOrientationDampingBase-a->damping);
    }
    if(!active)return;
    remaining=remaining_move(a,scale);
    Graphu64_ProjectVectorOntoPlane(&slide,&remaining,&a->normal);
    Graphu64_ScaleVector(&slide,&slide,scale-a->damping);
    end_slide(a,&slide);
}

/* Slides along the surface and keeps the whole speed. */
static void slide_at_speed(ActorMotion *a, bool active) {
    CVector3 remaining, slide;
    if(a->orientationActive!=0) a->projectedOrientation=Graphu64_ProjectVectorPreservingLength(&a->orientation,&a->normal);
    if(!active)return;
    remaining=remaining_move(a,g_collisionPreservedSlideFractionBase);
    slide=Graphu64_ProjectVectorPreservingLength(&remaining,&a->normal);
    end_slide(a,&slide);
}

/* A vector along the surface, a quarter of the way from its projection to one that keeps the length. */
static CVector3 blend_slide(CVector3 *vector, CVector3 *normal) {
    CVector3 flat, whole, blended;
    Graphu64_ProjectVectorOntoPlane(&flat,vector,normal);
    whole=Graphu64_ProjectVectorPreservingLength(vector,normal);
    Graphu64_InterpolateVector(&blended,0.25f,&flat,&whole);
    return blended;
}

static void slide_blended(ActorMotion *a, bool active) {
    const f32 scale=g_collisionBlendedSlideFractionBase;
    CVector3 remaining, slide;
    if(a->orientationActive!=0) {
        a->projectedOrientation=blend_slide(&a->orientation,&a->normal);
        Graphu64_ScaleVector(&a->projectedOrientation,&a->projectedOrientation,g_collisionBlendedSlideDampingBase-a->damping);
    }
    if(!active)return;
    remaining=remaining_move(a,scale);
    slide=blend_slide(&remaining,&a->normal);
    Graphu64_ScaleVector(&slide,&slide,scale-a->damping);
    end_slide(a,&slide);
}

/* Resolve contact response, updating translation and rotation along the contact normal. */
s32 CCollision_ApplyMotionResponse(ActorMotion *a) {
    const CCollisionInfo2_t *settings=a->motionSettings;
    bool active;
    if (a->collisionState==0) return 0;
    Graphu64_NormalizeVec3(&a->normal.x);
    a->position=a->end;
    a->projectedOrientation=a->orientation;
    step_back(a);
    if (climb_step(a)) return 1;
    settle_mode(a,settings);
    active=count_hit(a);
    switch(a->mode) {
    case 7:
        pass_through(a,active);
        return 1;
    case 1: case 8:
        stop_at_surface(a,active);
        return 0;
    case 3:
        bounce_off(a,settings,active);
        return 1;
    case 2:
        slide_along(a,active);
        return 1;
    case 4:
        slide_at_speed(a,active);
        return 1;
    case 5:
        slide_blended(a,active);
        return 1;
    case 6: default: return 0;
    }
}

/* Whether a value lies in a range, with both ends in it. */
static bool lies_within(f32 value, f32 low, f32 high) {
    return low <= value && value <= high;
}

/* The part of a segment at which it reaches the side of a range that it moves toward on one axis. */
static f32 side_parameter(f32 from, f32 to, f32 low, f32 high) {
    if (from < to) {
        return (low - from) / (to - from);
    }
    return (from - high) / (from - to);
}

static bool box_holds(const Box *box, const CVector3 *point) {
    return box->max.x >= point->x && box->max.y >= point->y && box->max.z >= point->z && box->min.x <= point->x &&
           box->min.y <= point->y && box->min.z <= point->z;
}


/* Tests a ray against an axis-aligned box: a ray starting inside the box hits at parameter 0; otherwise
 * each axis whose start and end differ gives the parameter where the ray reaches the box face it
 * approaches, and the first such hit nearer than the ray's current nearest hit whose point lies within the
 * face's other two extents is written out. Returns whether the box was hit. */

s32 CCollision_IntersectSegmentBox(ActorMotion *ray, Box *box, f32 *out) {
    const CVector3 *start = &ray->start;
    const CVector3 *end = &ray->end;
    f32 t;

    if (box_holds(box, start)) {
        *out = 0.0f;
        return 1;
    }
    if (start->x != end->x) {
        t = side_parameter(start->x, end->x, box->min.x, box->max.x);
        if (t < ray->blend && lies_within(start->y + t * ray->velocity.y, box->min.y, box->max.y) &&
            lies_within(start->z + t * ray->velocity.z, box->min.z, box->max.z)) {
            *out = t;
            return 1;
        }
    }
    if (start->y != end->y) {
        t = side_parameter(start->y, end->y, box->min.y, box->max.y);
        if (t < ray->blend && lies_within(start->x + t * ray->velocity.x, box->min.x, box->max.x) &&
            lies_within(start->z + t * ray->velocity.z, box->min.z, box->max.z)) {
            *out = t;
            return 1;
        }
    }
    if (start->z != end->z) {
        t = side_parameter(start->z, end->z, box->min.z, box->max.z);
        if (t < ray->blend && lies_within(start->x + t * ray->velocity.x, box->min.x, box->max.x) &&
            lies_within(start->y + t * ray->velocity.y, box->min.y, box->max.y)) {
            *out = t;
            return 1;
        }
    }
    return 0;
}

/* Tests a ray's horizontal segment against a rectangle (min x/z at 0 and 4, max x/z at 8 and 12): a start
 * point inside gives parameter 0; otherwise the crossing of the x edge facing the start is tried first and
 * then the z edge, each accepted when nearer than the ray's current nearest hit at 0x17C and landing within
 * the other axis's extent (using the ray's direction at 0x5C/0x64); the accepted parameter is stored and 1
 * is returned, 0 when the segment misses. */

s32 CCollision_IntersectSegmentRectangle(ActorMotion *ray, CQuatern *rect, f32 *t) {
    const CVector3 *start = &ray->start;
    const CVector3 *end = &ray->end;
    f32 param;

    if (rect->z >= start->x && rect->w >= start->z && rect->x <= start->x && rect->y <= start->z) {
        *t = 0.0f;
        return 1;
    }
    if (start->x != end->x) {
        param = side_parameter(start->x, end->x, rect->x, rect->z);
        if (param < ray->blend && lies_within(start->z + param * ray->velocity.z, rect->y, rect->w)) {
            *t = param;
            return 1;
        }
    }
    if (start->z != end->z) {
        param = side_parameter(start->z, end->z, rect->y, rect->w);
        if (param < ray->blend && lies_within(start->x + param * ray->velocity.x, rect->x, rect->z)) {
            *t = param;
            return 1;
        }
    }
    return 0;
}

const float k_CcollisionIntersectsegmentboxEncodedWordsBlock1[8] = {
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
    1.0f, 10.24f,
};

/* 800C8710_5.CPP */
#if !(defined(VERSION_US_REV1))
const float k_CcollisionIntersectsegmentboxEncodedWords[3] = {
    10.24f, 1.0f, 10.24f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ccollisionIntersectsegmentboxEncodedWordsBlock3UsRev1.c */
const float k_CcollisionIntersectsegmentboxEncodedWordsBlock3[1] = {
    10.24f,
};

/* ROM-grounded data: src/ccollisionIntersectsegmentboxEncodedWordsBlock2UsRev1.c */
const float k_CcollisionIntersectsegmentboxEncodedWordsBlock2[2] = {
    1.0f, 10.24f,
};
#endif

/* 800C878C.CPP */
