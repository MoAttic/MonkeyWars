#include <math.h>
#include <stdint.h>
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/PACKED.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "AI/EXTERNS.H"
#include "COMMON/OBJB.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "TYPES.H"
#include "qcommon/com_rng.h"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/GEOMETRY_CALLS.H"
#include "COMMON/GAMEPLAY_REACTION_RULES.H"
#include "ENGINE/GRAPHU64/GRAPHU64_BUILDLOOKATMATRIX.H"
extern f32 g_boundedIntegrationAndEaseConstants[2];


/* Builds a look-at view matrix (ultralib R_LookAtF) from an eye, a target and an up vector,
   substituting a fallback x component when the up vector is parallel to the view direction.
   Adapted from ultralib gu/lookat.c with single-precision const extern constants, the degenerate check and the 1.0 held in a temporary. */


/* Returns the normalised cross product of a path node's two edge vectors, cached in g_cachedSurfaceNormal for the last node seen, with a default up vector for a null node. Adapted from Region_GetCachedCeilingNormal, which it inlines to compute the raw cross product, with the result normalised through Graphu64_NormalizeVector_de and cached by a second last-node word; the inlined copy records its last node before copying its result. */


extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);


/* The way from one corner of a polygon to another along its ceiling. */
static CVector3 ceiling_edge(const CollisionBuildVertex *from, const CollisionBuildVertex *to) {
    CVector3 edge;

    edge.x = to->x - from->x;
    edge.y = to->ceiling - from->ceiling;
    edge.z = to->z - from->z;
    return edge;
}

/* Measures the cross product of the two edges that meet in the current corner of a node, into the shared cache. */
static void measure_ceiling_cross(const Node75 *node) {
    CVector3 arriving = ceiling_edge(node->prev, node->cur);
    CVector3 leaving = ceiling_edge(node->cur, node->next);

    Graphu64_CrossVectors(&g_cachedCeilingCrossProduct, &leaving, &arriving);
}

static inline CVector3 *cross_edges(CVector3 *out, Node75 *node) {
    if (node == 0) {
        g_cachedCeilingCrossProduct.x = 0;
        g_cachedCeilingCrossProduct.z = 0;
        g_cachedCeilingCrossProduct.y = g_defaultCeilingNormalY;
    } else if ((void *)node != g_cachedCeilingCrossProductNode) {
        measure_ceiling_cross(node);
    }
    g_cachedCeilingCrossProductNode = node;
    *out = g_cachedCeilingCrossProduct;
    return out;
}

/** Brings an angle within reach of a wrapping loop. A step of one turn does not move a huge angle, so one far out is
 * reduced by whole turns first, and one that is not finite counts as zero. */
f32 Graphu64_ReduceAngle(f32 angle) {
    if (!isfinite(angle)) {
        return 0.0f;
    }
    if (fabsf(angle) > 1000.0f) {
        return fmodf(angle, 6.2831855f);
    }
    return angle;
}

/** Draws a number from 0 to 0x7FFFFFFF from the Shared authority stream. */
s32 Graphu64_NextRandom(void) {
    return (s32)(motech_rng_next_u32(Com_RngSharedAuthority()) >> 1U);
}

/** Draws a number from 0 to 0x7FFF from the Shared event generator. */
s32 Graphu64_NextEventRandom(void) {
    return (s32)Com_RngSharedEvent();
}

/** Draws a float from 0 up to, not including, range from the Shared authority stream. */
f32 Graphu64_RandomFloat(f32 range) {
    return motech_rng_unit_f32(Com_RngSharedAuthority()) * range;
}

f32 Graphu64_ArcCos(f32 cosineValue) {
    f32 tableCoordinate;
    f32 interpolatedAngle;
    f32 lowerSample;
    s32 sampleIndex;
    s32 negativeInput;

    negativeInput = 1;
    if (cosineValue < 0.0f) {
        tableCoordinate = cosineValue * g_arcCosNegativeInputScale;
    } else {
        tableCoordinate = cosineValue * g_arcCosPositiveInputScale;
        negativeInput = 0;
    }
    /* The coordinate indexes the sample tables only when it lies inside them. A cosine past 1 in either direction takes
     * the endpoint, and so does one that is not a number, which no integer conversion can take. */
    if (tableCoordinate >= 0.0f && tableCoordinate < g_arcCosInterpolationLimit) {
        sampleIndex = (s32) tableCoordinate;
        lowerSample = g_arcCosLowerSamples[sampleIndex];
        interpolatedAngle = lowerSample + ((tableCoordinate - (f32) sampleIndex) * (g_arcCosUpperSamples[sampleIndex] - lowerSample));
        if (negativeInput != 0) {
            return g_arcCosNegativeAngleBase - interpolatedAngle;
        }
        return interpolatedAngle;
    }
    if (negativeInput != 0) {
        tableCoordinate = g_arcCosEndpoint;
        return g_arcCosNegativeEndpointBase - tableCoordinate;
    }
    return g_arcCosEndpoint;
}

f32 Graphu64_IntegrateBoundedValue(f32 value, f32 velocity, f32 limit, f32 frameStep) {
    if (velocity < 0.0f) {
        if (value <= -limit) {
            return value;
        }
    }
    if (0.0f < velocity) {
        if (limit <= value) {
            return value;
        }
    }
    const s32 rising_from_below = value < 0.0f && 0.0f < velocity;
    const s32 falling_from_above = 0.0f < value && velocity < 0.0f;
    if (rising_from_below || falling_from_above) {
        velocity *= g_boundedIntegrationAndEaseConstants[0];
    }
    value += velocity * frameStep;
    if (velocity < 0.0f) {
        if (value < -limit) {
            value = -limit;
        }
    } else if (limit < value) {
        value = limit;
    }
    return value;
}

f32 Graphu64_DecayToZero(f32 value, f32 rate, f32 frameStep) {
    f32 zero;

    zero = 0.0f;
    if (zero < value) {
        value -= rate * frameStep;
        if (value < zero) {
            value = zero;
        }
    } else if (value < zero) {
        value += rate * frameStep;
        if (zero < value) {
            value = zero;
        }
    }
    return value;
}

f32 Graphu64_ApproachValue(f32 current, f32 target, f32 rate, f32 frameStep) {
    f32 value;
    value = current;
    if (value < target) {
        value += rate * frameStep;
        if (target < value) {
            value = target;
        }
    }
    else if (target < value) {
        value -= rate * frameStep;
        if (value < target) {
            value = target;
        }
    }
    return value;
}

void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep) {
    f32 current;
    f32 next;

    current = *value;
    next = (target - current) * rate * frameStep;
    if (rate == g_boundedIntegrationAndEaseConstants[1]) {
        *value = target;
    } else if (current < target) {
        *value += next;
        if (target < *value) {
            *value = target;
        }
    } else if (target < current) {
        *value += next;
        if (*value < target) {
            *value = target;
        }
    }
}

s32 Graphu64_IntegrateBoundedInteger(s32 value, s32 velocity, s32 limit)
{
    const f32 step = (f32)velocity * g_frameElapsedTime;
    /* Wide enough for every sum and for the negation of any limit. A step that is not a number moves nothing. */
    double next = (double)value + (isnan(step) ? 0.0 : trunc((double)step));
    const double bound = velocity < 0 ? -(double)limit : (double)limit;

    if (velocity < 0 ? next < bound : bound < next) {
        next = bound;
    }
    if (next >= (double)INT32_MAX) {
        return INT32_MAX;
    }
    if (next <= (double)INT32_MIN) {
        return INT32_MIN;
    }
    return (s32)next;
}

f32 Graphu64_NegateWrappedValue(f32 value)
{
    f32 val = Graphu64_ReduceAngle(value);

    while (val < g_wrappedValueLowerConstants[0]) {
        val += g_wrappedValueLowerConstants[1];
    }
    while (g_wrappedValueUpperConstants[0] < val) {
        val -= g_wrappedValueUpperConstants[1];
    }
    return -val;
}

f32 Graphu64_GetNegatedWrappedDifference(f32 angleA, f32 angleB) {
    f32 difference;
    f32 wrappedB;

    wrappedB = Graphu64_ReduceAngle(angleB);
    if (wrappedB < g_wrappedAngleLowerConstants[0]) {
        do {
            wrappedB += g_wrappedAngleLowerConstants[1];
        } while (wrappedB < g_wrappedAngleLowerConstants[0]);
    }
    if (g_wrappedAngleUpperConstants[0] < wrappedB) {
        do {
            wrappedB -= g_wrappedAngleUpperConstants[1];
        } while (g_wrappedAngleUpperConstants[0] < wrappedB);
    }
    difference = Graphu64_ReduceAngle(angleA - wrappedB);
    if (difference < g_wrappedDifferenceLowerConstants[0]) {
        do {
            difference += g_wrappedDifferenceLowerConstants[1];
        } while (difference < g_wrappedDifferenceLowerConstants[0]);
    }
    if (g_wrappedDifferenceUpperConstants[0] < difference) {
        do {
            difference -= g_wrappedDifferenceUpperConstants[1];
        } while (g_wrappedDifferenceUpperConstants[0] < difference);
    }
    return -difference;
}

/** Blends two bounds by one Shared authority draw. The bounds may be equal or reversed. */
f32 Graphu64_RandomBetween(f32 shakeMin, f32 shakeMax) {
    f32 unit = motech_rng_unit_f32(Com_RngSharedAuthority());

    return (unit * shakeMin) + ((1.0f - unit) * shakeMax);
}

/** Blends two bounds by one draw of the camera's Local generator, for a shake that only a picture shows. */
f32 Graphu64_ShakeBetween(f32 shakeMin, f32 shakeMax) {
    const f32 unit = motech_rng_unit_f32(Com_RngLocal(COM_RNG_CAMERA));

    return (unit * shakeMin) + ((1.0f - unit) * shakeMax);
}

s32 Graphu64_UpdateCountdown(f32 *countdown)
{
    const f32 remaining = (*countdown) - g_frameElapsedTime;

    *countdown = remaining;
    if (!(remaining <= 0.0f)) {
        return 0;
    }
    *countdown = 0.0f;
    return 1;
}

/** Copy two 3-vectors, then derive an edge vector, its z-component twice, and a negated x. */
void Graphu64_InitializeEdge(void *geometryEdge, void *startPoint, void *endPoint) {
    GeometryEdge *dst = geometryEdge;
    CVector3 *a = startPoint;
    CVector3 *b = endPoint;
    f32 zdiff;

    dst->start = *a;
    dst->end = *b;
    dst->direction.x = b->x - a->x;
    dst->direction.y = b->y - a->y;
    zdiff = b->z - a->z;
    dst->normal.y = 0.0f;
    dst->normal.z = -dst->direction.x;
    dst->direction.z = zdiff;
    dst->normal.x = zdiff;
}

/* Sets the unit direction of an edge from the square of its length and the pooled 1. An edge of no length has none. */
static void set_unit_direction(GeometryEdge *edge, f32 lengthSquared, f32 unit) {
    if (lengthSquared != 0.0f) {
        const f32 scale = unit / sqrtf(lengthSquared);
        edge->unitDirection.x = edge->direction.x * scale;
        edge->unitDirection.y = edge->direction.y * scale;
        edge->unitDirection.z = edge->direction.z * scale;
    } else {
        edge->unitDirection.x = 0.0f;
        edge->unitDirection.y = 0.0f;
        edge->unitDirection.z = 0.0f;
    }
}

void Graphu64_NormalizeEdgeHorizontal(GeometryEdge *o)
{
    const f32 lengthSquared = (o->direction.x * o->direction.x) +
                              (o->direction.z * o->direction.z);

    set_unit_direction(o, lengthSquared, *(f32 *)(void *)&g_horizontalEdgeNormalizeScale);
}

void Graphu64_NormalizeEdgeDirection(GeometryEdge *o)
{
    const f32 lengthSquared = (o->direction.x * o->direction.x) +
                              (o->direction.y * o->direction.y) +
                              (o->direction.z * o->direction.z);

    set_unit_direction(o, lengthSquared, g_edgeDirectionNormalizeScale);
}

s32 Graphu64_GetHorizontalIntersectionParameter(f32 *edgePlane, f32 *intersectingEdge, f32 *parameterOutput) {
    CVector3 delta;
    f32 directionDotNormal;
    s32 result;

    delta.x = intersectingEdge[0] - edgePlane[0];
    delta.z = intersectingEdge[2] - edgePlane[2];
    directionDotNormal = (intersectingEdge[6] * edgePlane[12]) + (intersectingEdge[8] * edgePlane[14]);
    result = 0;
    if (directionDotNormal != 0.0f) {
        result = 1;
        *parameterOutput = ((delta.x * edgePlane[12]) + (delta.z * edgePlane[14])) / -directionDotNormal;
    }
    return result;
}

/** Half-plane test: is pointPosition on the positive side of geometryEdge's normal (at +0x30)? */
s32 Graphu64_IsPointOnPositiveEdgeSide(void *geometryEdge, void *pointPosition) {
    GeometryEdge *edge = geometryEdge;
    CVector3 *point = pointPosition;
    CVector3 normal;
    CVector3 delta;
    s32 result;

    normal = edge->normal;
    delta.x = point->x - edge->start.x;
    delta.z = point->z - edge->start.z;
    result = 0;
    if (!(((normal.x * delta.x) + (normal.z * delta.z)) <= 0.0f)) {
        result = 1;
    }
    return result;
}

void Graphu64_BuildLookAtMatrix(float mf[4][4], float xEye, float yEye, float zEye,
                   float xAt, float yAt, float zAt,
                   float xUp, float yUp, float zUp)
{
    float one, len, xLook, yLook, zLook, xRight, yRight, zRight;

    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++) {
            mf[row][column] = row == column ? 1.0f : 0.0f;
        }
    }

    xLook = xAt - xEye;
    yLook = yAt - yEye;
    zLook = zAt - zEye;

    /* An eye on its target, or a point that is not finite, gives no direction to look in: it looks down +z. */
    len = sqrtf(xLook * xLook + yLook * yLook + zLook * zLook);
    if (!(len > 0.0f) || !isfinite(len)) {
        xLook = 0.0f;
        yLook = 0.0f;
        zLook = 1.0f;
        len = 1.0f;
    }
    len = g_lookAtNormalizeAndFallbackConstants[0] / len;
    xLook *= len;
    yLook *= len;
    zLook *= len;

    xRight = yUp * zLook - zUp * yLook;
    yRight = zUp * xLook - xUp * zLook;
    zRight = xUp * yLook - yUp * xLook;
    if (xRight == 0.0f && yRight == 0.0f && zRight == 0.0f) {
        /* The fallback axis must not lie along the view itself. */
        if (yLook == 0.0f && zLook == 0.0f) {
            zRight = g_lookAtNormalizeAndFallbackConstants[1];
        } else {
            xRight = g_lookAtNormalizeAndFallbackConstants[1];
        }
    }
    one = g_lookAtHomogeneousScale;
    len = one / sqrtf(xRight * xRight + yRight * yRight + zRight * zRight);
    xRight *= len;
    yRight *= len;
    zRight *= len;

    xUp = yLook * zRight - zLook * yRight;
    yUp = zLook * xRight - xLook * zRight;
    zUp = xLook * yRight - yLook * xRight;
    len = one / sqrtf(xUp * xUp + yUp * yUp + zUp * zUp);
    xUp *= len;
    yUp *= len;
    zUp *= len;

    mf[0][0] = xRight;
    mf[1][0] = yRight;
    mf[2][0] = zRight;
    mf[3][0] = -(xEye * xRight + yEye * yRight + zEye * zRight);

    mf[0][1] = xUp;
    mf[1][1] = yUp;
    mf[2][1] = zUp;
    mf[3][1] = -(xEye * xUp + yEye * yUp + zEye * zUp);

    mf[0][2] = xLook;
    mf[1][2] = yLook;
    mf[2][2] = zLook;
    mf[3][2] = -(xEye * xLook + yEye * yLook + zEye * zLook);

    mf[0][3] = 0;
    mf[1][3] = 0;
    mf[2][3] = 0;
    mf[3][3] = one;
}

CVector3 *Graphu64_GetCachedSurfaceNormal(CVector3 *out, Node75 *node) {
    if (node == 0) {
        ((CVector3 *)&g_cachedSurfaceNormal)->x = 0;
        ((CVector3 *)&g_cachedSurfaceNormal)->z = 0;
        ((CVector3 *)&g_cachedSurfaceNormal)->y = g_cachedSurfaceDefaultNormalY;
    } else if ((void *)node != g_cachedSurfaceNormalNode) {
#line 522
        cross_edges((CVector3 *)&g_cachedSurfaceNormal, node);
        Graphu64_NormalizeVec3((f32 *)((CVector3 *)&g_cachedSurfaceNormal));
    }
    *out = *(CVector3 *)&g_cachedSurfaceNormal;
    g_cachedSurfaceNormalNode = node;
#line 527
    return out;
}

f32 Graphu64_GetTrianglePlaneHeight(Node75 *node, f32 x, f32 z) {
    CVector3 normal;
    CVector3 point;
    char *p;

    if (node == 0) {
        return 0.0f;
    }
    if ((void *)node != g_cachedCeilingCrossProductNode) {
        measure_ceiling_cross(node);
    }
    normal = g_cachedCeilingCrossProduct;
    g_cachedCeilingCrossProductNode = node;
#line 564
    if (normal.y == 0.0f) {
        return ((((CollisionBuildVertex *)(node->prev)))->ceiling +
#line 566
                (((CollisionBuildVertex *)(node->cur)))->ceiling +
#line 567
                (((CollisionBuildVertex *)(node->next)))->ceiling) * g_cachedSurfaceCeilingAverageScale;
#line 568
    }
    p = ((char *)(node->prev));
#line 570
    point.x = ((CollisionBuildVertex *)(void *)p)->x;
    p = ((char *)(node->prev));
#line 572
    point.y = ((CollisionBuildVertex *)(void *)p)->ceiling;
    p = ((char *)(node->prev));
#line 574
    point.z = ((CollisionBuildVertex *)(void *)p)->z;
    return (((point.z - z) * normal.z) +
            ((point.x - x) * normal.x) + (point.y * normal.y)) /
           normal.y;
}
