/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Vector, angle and timed approach helpers of the engine on zero, subnormal, huge and non finite
 * inputs. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PACKED.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR3.H"
#include "TYPES.H"
#include "test_check.h"
#include "test_matrix.h"

#include <float.h>
#include <math.h>
#include <string.h>

extern float g_frameElapsedTime;

extern f32 Graphu64_ArcCos(f32 cosine);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern f32 Graphu64_GetVerticalAngle(f32 *delta);
extern f32 Graphu64_GetAngleDistance(f32 target, f32 current);
extern void Graphu64_AddVec3(CVector3 *out, CVector3 *a, CVector3 *b);
extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern void Graphu64_InterpolateVector(CVector3 *out, f32 t, void *a, void *b);
extern void Graphu64_NormalizeVec3(f32 *vector);
extern void Graphu64_InterpolateAtHeight(CVector3 *out, CVector3 *a, CVector3 *b, f32 y);
extern void *Graphu64_ReflectVector(CVector3 *out, CVector3 *in, CVector3 *normal, f32 restitution);
extern void *Graphu64_ProjectVectorOntoPlane(CVector3 *out, CVector3 *in, CVector3 *normal);
extern CVector3 *Graphu64_ProjectOntoCrossNormal(CVector3 *out, CVector3 *value, CVector3 *a,
                                                 CVector3 *b);
extern CVector3 Graphu64_ProjectVectorPreservingLength(CVector3 *in, CVector3 *normal);
extern s32 Graphu64_LimitVectorLength(f32 *vector, f32 limit);
extern void Graphu64_ClampMotionLength(CVector3 *motion, f32 limit);
extern f32 Graphu64_GetSquaredDistance(f32 *a, f32 *b);
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);
extern f32 Graphu64_NegateWrappedValue(f32 value);
extern f32 Graphu64_GetNegatedWrappedDifference(f32 a, f32 b);
extern void Graphu64_WrapPeriodicValue(f32 *value);
extern f32 Graphu64_GetWrappedDifference(f32 a, f32 b);
extern f32 Graphu64_InterpolateWrappedValue(f32 fraction, f32 first, f32 second);
extern f32 Graphu64_IntegrateBoundedValue(f32 value, f32 velocity, f32 limit, f32 frameStep);
extern s32 Graphu64_IntegrateBoundedInteger(s32 value, s32 velocity, s32 limit);
extern f32 Graphu64_DecayToZero(f32 value, f32 rate, f32 frameStep);
extern f32 Graphu64_ApproachValue(f32 current, f32 target, f32 rate, f32 frameStep);
extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern s32 Graphu64_UpdateCountdown(f32 *countdown);
extern void Graphu64_NormalizeEdgeHorizontal(GeometryEdge *edge);
extern void Graphu64_NormalizeEdgeDirection(GeometryEdge *edge);
extern s32 Graphu64_IsPointOnPositiveEdgeSide(void *edge, void *point);
extern void Graphu64_InitializeEdge(void *edge, void *start, void *end);
extern f32 Graphu64_GetTrianglePlaneHeight(Node75 *node, f32 x, f32 z);
extern CVector3 *Graphu64_GetCachedSurfaceNormal(CVector3 *out, Node75 *node);

static const float pi = 3.14159274f;
static const float two_pi = 6.28318548f;

static bool near(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

static bool near_vector(CVector3 v, float x, float y, float z, float tolerance) {
    return near(v.x, x, tolerance) && near(v.y, y, tolerance) && near(v.z, z, tolerance);
}

static float angle_gap(float a, float b) {
    return fabsf(remainderf(a - b, two_pi));
}

static void test_arc_cos_domain(void) {
    for (int i = -2000; i <= 2000; i++) {
        float c = (float)i / 2000.0f;
        float angle = Graphu64_ArcCos(c);
        Test_Check(near(angle, acosf(c), 0.04f), "arc cosine follows acos over the whole domain");
    }
    Test_Check(Graphu64_ArcCos(1.0f) == 0.0f, "arc cosine of 1 is 0");
    Test_Check(near(Graphu64_ArcCos(-1.0f), pi, 1e-6f), "arc cosine of -1 is pi");
    Test_Check(Graphu64_ArcCos(1.0000001f) == 0.0f, "a cosine just above 1 clamps");
    Test_Check(near(Graphu64_ArcCos(-1.0000001f), pi, 1e-3f), "a cosine just below -1 clamps");
    Test_Check(Graphu64_ArcCos(1000.0f) == 0.0f, "a far too large cosine clamps");
    Test_Check(near(Graphu64_ArcCos(-1000.0f), pi, 1e-6f), "a far too small cosine clamps");
    Test_Check(near(Graphu64_ArcCos(FLT_TRUE_MIN), pi / 2.0f, 2e-3f),
               "a subnormal cosine is a right angle");
    Test_Check(near(Graphu64_ArcCos(-0.0f), pi / 2.0f, 2e-3f), "negative zero is a right angle");
}

static void test_horizontal_angle(void) {
    CVector3 zero = {0.0f, 5.0f, 0.0f};
    CVector3 tiny = {FLT_TRUE_MIN, 0.0f, FLT_TRUE_MIN};
    Test_Check(Graphu64_GetHorizontalAngle(&zero) == 0.0f, "a vertical direction has heading 0");
    Test_Check(Graphu64_GetHorizontalAngle(&tiny) == 0.0f,
               "a subnormal direction underflows to heading 0");
    for (int degrees = 0; degrees < 360; degrees++) {
        float a = (float)degrees * pi / 180.0f;
        CVector3 v = {sinf(a) * 7.0f, 3.0f, cosf(a) * 7.0f};
        float heading = Graphu64_GetHorizontalAngle(&v);
        Test_Check(angle_gap(heading, atan2f(-v.x, -v.z)) < 3e-3f,
                   "heading matches atan2 on every degree");
    }
    CVector3 huge = {1e30f, 0.0f, 1e30f};
    Test_Check(isfinite(Graphu64_GetHorizontalAngle(&huge)),
               "a huge direction still gives a finite heading");
}

static void test_vertical_angle(void) {
    float flat[3] = {3.0f, 0.0f, 4.0f};
    float zero[3] = {0.0f, 0.0f, 0.0f};
    float tiny[3] = {0.0f, FLT_TRUE_MIN, 0.0f};
    float up[3] = {0.0f, 9.0f, 0.0f};
    float down[3] = {0.0f, -9.0f, 0.0f};
    float slope[3] = {0.0f, 1.0f, 1.0f};
    float huge[3] = {0.0f, 1e20f, 0.0f};
    Test_Check(Graphu64_GetVerticalAngle(flat) == 0.0f, "a flat direction has no pitch");
    Test_Check(Graphu64_GetVerticalAngle(zero) == 0.0f, "a zero direction has no pitch");
    Test_Check(Graphu64_GetVerticalAngle(tiny) == 0.0f, "a subnormal direction has no pitch");
    Test_Check(near(Graphu64_GetVerticalAngle(up), -pi / 2.0f, 1e-5f),
               "straight up pitches to -pi/2");
    Test_Check(near(Graphu64_GetVerticalAngle(down), pi / 2.0f, 1e-5f),
               "straight down pitches to pi/2");
    Test_Check(near(Graphu64_GetVerticalAngle(slope), -pi / 4.0f, 3e-3f), "a 45 degree rise");
    Test_Check(isfinite(Graphu64_GetVerticalAngle(huge)),
               "a length that overflows still gives a finite pitch");
}

static void test_angle_distance_and_wrap(void) {
    for (int i = -720; i <= 720; i += 7) {
        float a = (float)i * pi / 180.0f;
        float b = (float)(i * 3 + 11) * pi / 180.0f;
        float distance = Graphu64_GetAngleDistance(a, b);
        Test_Check(distance >= 0.0f && distance <= pi + 1e-4f, "angle distance stays in [0, pi]");
        Test_Check(near(distance, angle_gap(a, b), 1e-3f), "angle distance is the shortest arc");

        float wrapped = a;
        Graphu64_WrapPeriodicValue(&wrapped);
        Test_Check(wrapped >= -pi && wrapped < pi, "wrapping lands in [-pi, pi)");
        Test_Check(angle_gap(wrapped, a) < 1e-3f, "wrapping keeps the direction");

        float negated = Graphu64_NegateWrappedValue(a);
        Test_Check(fabsf(negated) <= pi + 1e-5f && angle_gap(negated, -a) < 1e-3f, "negated wrap");
        float difference = Graphu64_GetNegatedWrappedDifference(a, b);
        Test_Check(fabsf(difference) <= pi + 1e-5f && angle_gap(difference, b - a) < 1e-3f,
                   "negated difference");
        Test_Check(angle_gap(Graphu64_GetWrappedDifference(a, b), a - b) < 1e-3f,
                   "wrapped difference");
    }
    float edge = pi;
    Graphu64_WrapPeriodicValue(&edge);
    Test_Check(near(edge, -pi, 1e-6f), "pi itself wraps to -pi");
    float many = 1000.0f * two_pi + 1.0f;
    Graphu64_WrapPeriodicValue(&many);
    Test_Check(near(many, 1.0f, 0.1f), "a thousand turns still come back");
    float nan_value = NAN;
    Graphu64_WrapPeriodicValue(&nan_value);
    Test_Check(isnan(nan_value), "NaN passes through the wrap without hanging");
    Test_Check(Graphu64_NegateWrappedValue(NAN) == 0.0f, "NaN is zero after the negated wrap");

    /* The seam at pi: the short way from 3.1 to -3.1 goes through pi, not through 0. */
    Test_Check(angle_gap(Graphu64_InterpolateWrappedValue(0.5f, 3.1f, -3.1f), pi) < 1e-4f,
               "short way over the seam");
    Test_Check(angle_gap(Graphu64_InterpolateWrappedValue(0.0f, -3.1f, 3.1f), -3.1f) < 1e-4f,
               "fraction 0");
    Test_Check(angle_gap(Graphu64_InterpolateWrappedValue(1.0f, -3.1f, 3.1f), 3.1f) < 1e-4f,
               "fraction 1");
}

static void test_vector_arithmetic(void) {
    CVector3 a = {1.0f, 0.0f, 0.0f};
    CVector3 b = {0.0f, 1.0f, 0.0f};
    CVector3 out;
    Graphu64_CrossVectors(&out, &a, &b);
    Test_Check(near_vector(out, 0.0f, 0.0f, 1.0f, 0.0f), "x cross y is z");
    Graphu64_CrossVectors(&out, &a, &a);
    Test_Check(near_vector(out, 0.0f, 0.0f, 0.0f, 0.0f), "a vector crossed with itself is zero");

    CVector3 big = {FLT_MAX, -FLT_MAX, INFINITY};
    Graphu64_AddVec3(&out, &big, &big);
    Test_Check(isinf(out.x) && isinf(out.y) && isinf(out.z), "overflow saturates to infinity");
    Graphu64_SubtractVectors(&out, &big, &big);
    Test_Check(out.x == 0.0f && out.y == 0.0f && isnan(out.z), "infinity minus infinity is NaN");

    Graphu64_AddVec3(&a, &a, &a);
    Test_Check(near_vector(a, 2.0f, 0.0f, 0.0f, 0.0f), "an output may alias both inputs");

    CVector3 from = {1.0f, 2.0f, 3.0f};
    CVector3 to = {5.0f, 6.0f, 7.0f};
    Graphu64_InterpolateVector(&out, 0.0f, &from, &to);
    Test_Check(near_vector(out, 1.0f, 2.0f, 3.0f, 0.0f), "fraction 0 is the start");
    Graphu64_InterpolateVector(&out, 2.0f, &from, &to);
    Test_Check(near_vector(out, 9.0f, 10.0f, 11.0f, 0.0f), "a fraction above 1 extrapolates");

    Graphu64_InterpolateAtHeight(&out, &from, &to, 4.0f);
    Test_Check(near_vector(out, 3.0f, 4.0f, 5.0f, 1e-6f), "segment meets the plane");
    CVector3 level = {9.0f, 2.0f, 9.0f};
    Graphu64_InterpolateAtHeight(&out, &from, &level, 100.0f);
    Test_Check(near_vector(out, 1.0f, 2.0f, 3.0f, 0.0f), "a level segment returns its start");
}

static void test_normalize_and_limit(void) {
    float zero[3] = {0.0f, 0.0f, 0.0f};
    Graphu64_NormalizeVec3(zero);
    Test_Check(zero[0] == 0.0f && zero[1] == 0.0f && zero[2] == 0.0f, "the zero vector stays zero");
    float tiny[3] = {FLT_TRUE_MIN, 0.0f, 0.0f};
    Graphu64_NormalizeVec3(tiny);
    Test_Check(tiny[0] == FLT_TRUE_MIN, "a length that underflows leaves the vector");
    float huge[3] = {1e30f, 1e30f, 0.0f};
    Graphu64_NormalizeVec3(huge);
    Test_Check(isfinite(huge[0]) && isfinite(huge[1]) && isfinite(huge[2]),
               "an overflowing length stays finite");
    float ordinary[3] = {3.0f, 0.0f, -4.0f};
    Graphu64_NormalizeVec3(ordinary);
    Test_Check(near(ordinary[0], 0.6f, 1e-6f) && near(ordinary[2], -0.8f, 1e-6f), "unit length");

    float vector[3] = {3.0f, 4.0f, 0.0f};
    Test_Check(Graphu64_LimitVectorLength(vector, 5.0f) == 0 && vector[0] == 3.0f,
               "on the limit is not cut");
    Test_Check(Graphu64_LimitVectorLength(vector, 1.0f) == 1 && near(vector[1], 0.8f, 1e-6f),
               "cut to the limit");
    Test_Check(Graphu64_LimitVectorLength(vector, 0.0f) == 1 && vector[0] == 0.0f &&
                   vector[1] == 0.0f,
               "limit 0");
    Test_Check(Graphu64_LimitVectorLength(vector, 0.0f) == 0, "zero vector under limit 0");
    float not_a_number[3] = {NAN, 1.0f, 1.0f};
    Test_Check(Graphu64_LimitVectorLength(not_a_number, 1.0f) == 0 && not_a_number[1] == 1.0f,
               "NaN is left alone");

    CVector3 motion = {0.0f, -10.0f, 0.0f};
    Graphu64_ClampMotionLength(&motion, 2.0f);
    Test_Check(near_vector(motion, 0.0f, -2.0f, 0.0f, 1e-6f), "motion clamped");
    Graphu64_ClampMotionLength(&motion, 100.0f);
    Test_Check(near_vector(motion, 0.0f, -2.0f, 0.0f, 1e-6f), "short motion kept");

    float a[3] = {0.0f, 0.0f, 0.0f};
    float b[3] = {2.0f, 3.0f, 6.0f};
    Test_Check(Graphu64_GetSquaredDistance(a, b) == 49.0f, "squared distance");
    Test_Check(Graphu64_GetPointDistance(a, b) == 7.0f, "distance");
    Test_Check(Graphu64_GetPointDistance(b, b) == 0.0f, "distance to itself");
    b[0] = INFINITY;
    Test_Check(isinf(Graphu64_GetPointDistance(a, b)), "distance to infinity");
}

static void test_projection_and_reflection(void) {
    CVector3 in = {1.0f, -1.0f, 2.0f};
    CVector3 normal = {0.0f, 1.0f, 0.0f};
    CVector3 zero = {0.0f, 0.0f, 0.0f};
    CVector3 out;
    Test_Check(Graphu64_ReflectVector(&out, &in, &normal, 1.0f) == &out,
               "reflect returns its output");
    Test_Check(near_vector(out, 1.0f, 1.0f, 2.0f, 0.0f), "perfect bounce");
    Graphu64_ReflectVector(&out, &in, &normal, 0.0f);
    Test_Check(near_vector(out, 1.0f, 0.0f, 2.0f, 0.0f), "dead bounce slides");
    Graphu64_ReflectVector(&out, &in, &zero, 1.0f);
    Test_Check(near_vector(out, 1.0f, -1.0f, 2.0f, 0.0f), "a zero normal changes nothing");
    Graphu64_ProjectVectorOntoPlane(&out, &in, &normal);
    Test_Check(near_vector(out, 1.0f, 0.0f, 2.0f, 0.0f), "onto the plane");

    CVector3 slid = Graphu64_ProjectVectorPreservingLength(&in, &normal);
    Test_Check(near(sqrtf(slid.x * slid.x + slid.z * slid.z), sqrtf(6.0f), 1e-5f) && slid.y == 0.0f,
               "length kept");
    CVector3 along = {0.0f, 5.0f, 0.0f};
    slid = Graphu64_ProjectVectorPreservingLength(&along, &normal);
    Test_Check(near_vector(slid, 0.0f, 0.0f, 0.0f, 0.0f),
               "a vector along the normal projects to zero, not NaN");

    CVector3 x = {2.0f, 0.0f, 0.0f};
    CVector3 z = {0.0f, 0.0f, 3.0f};
    Graphu64_ProjectOntoCrossNormal(&out, &in, &x, &z);
    Test_Check(near_vector(out, 0.0f, -1.0f, 0.0f, 1e-6f), "onto the normal of two edges");
    Graphu64_ProjectOntoCrossNormal(&out, &in, &x, &x);
    Test_Check(near_vector(out, 0.0f, 0.0f, 0.0f, 0.0f), "parallel edges give zero, not NaN");
}

/* Every display rate, as a step of one frame in seconds: the approach never passes its target and
 * arrives on time. */
static void test_timed_steps_at_every_rate(void) {
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; r++) {
        unsigned hz = test_matrix_rates[r].hz;
        g_frameElapsedTime = 1.0f / (float)hz;
        float up = -1.0f, down = 1.0f, approach = 0.0f, eased = 0.0f, bounded = 0.0f,
              countdown = 1.0f;
        unsigned fired_at = 0;
        for (unsigned frame = 1; frame <= hz + 2; frame++) {
            up = Graphu64_DecayToZero(up, 1.0f, g_frameElapsedTime);
            down = Graphu64_DecayToZero(down, 1.0f, g_frameElapsedTime);
            approach = Graphu64_ApproachValue(approach, 2.0f, 2.0f, g_frameElapsedTime);
            Graphu64_EaseValueToward(&eased, 3.0f, 4.0f, g_frameElapsedTime);
            bounded = Graphu64_IntegrateBoundedValue(bounded, 2.0f, 1.0f, g_frameElapsedTime);
            Test_Check(up <= 0.0f && down >= 0.0f, "decay never crosses zero");
            Test_Check(approach <= 2.0f && eased <= 3.0f && bounded <= 1.0f,
                       "no step passes its target");
            if (Graphu64_UpdateCountdown(&countdown) && fired_at == 0) {
                fired_at = frame;
            }
        }
        Test_Check(up == 0.0f && down == 0.0f, "decay reaches zero");
        Test_Check(approach == 2.0f && bounded == 1.0f, "approach reaches its target");
        Test_Check(eased > 2.9f, "ease closes on its target");
        Test_Check(fired_at >= hz - 1 && fired_at <= hz + 1,
                   "a one second countdown ends after one second");
        Test_Check(countdown <= 0.0f, "an ended countdown does not count up");
    }

    g_frameElapsedTime = 0.0f;
    Test_Check(Graphu64_DecayToZero(5.0f, 1.0f, g_frameElapsedTime) == 5.0f, "no time, no decay");
    Test_Check(Graphu64_ApproachValue(1.0f, 2.0f, 9.0f, g_frameElapsedTime) == 1.0f, "no time, no approach");
    g_frameElapsedTime = 1e9f;
    Test_Check(Graphu64_DecayToZero(-5.0f, 1.0f, g_frameElapsedTime) == 0.0f, "a huge step stops at zero");
    Test_Check(Graphu64_ApproachValue(9.0f, -2.0f, 1.0f, g_frameElapsedTime) == -2.0f,
               "a huge step stops at the target");
    float eased = 10.0f;
    Graphu64_EaseValueToward(&eased, 1.0f, 2.0f, g_frameElapsedTime);
    Test_Check(eased == 1.0f, "a huge ease step stops at the target");
    Test_Check(Graphu64_IntegrateBoundedValue(0.0f, -1.0f, 4.0f, g_frameElapsedTime) == -4.0f, "lower bound");
    Test_Check(Graphu64_IntegrateBoundedValue(9.0f, 1.0f, 4.0f, g_frameElapsedTime) == 9.0f, "already past the bound");

    g_frameElapsedTime = 1.0f;
    Test_Check(Graphu64_IntegrateBoundedInteger(5, 10, 12) == 12, "integer upper bound");
    Test_Check(Graphu64_IntegrateBoundedInteger(-5, -10, 12) == -12, "integer lower bound");
    Test_Check(Graphu64_IntegrateBoundedInteger(5, 0, 12) == 5, "no velocity");
    Test_Check(Graphu64_IntegrateBoundedInteger(0, 1000, 0) == 0, "limit 0");
}

static void test_edges_and_missing_surfaces(void) {
    GeometryEdge edge;
    memset(&edge, 0, sizeof edge);
    CVector3 start = {1.0f, 1.0f, 1.0f};
    Graphu64_InitializeEdge(&edge, &start, &start);
    Graphu64_NormalizeEdgeHorizontal(&edge);
    Test_Check(near_vector(edge.unitDirection, 0.0f, 0.0f, 0.0f, 0.0f),
               "a point edge has no direction");
    Graphu64_NormalizeEdgeDirection(&edge);
    Test_Check(near_vector(edge.unitDirection, 0.0f, 0.0f, 0.0f, 0.0f),
               "a point edge has no 3d direction");
    Test_Check(Graphu64_IsPointOnPositiveEdgeSide(&edge, &start) == 0,
               "a point edge has no positive side");

    CVector3 end = {1.0f, 4.0f, 5.0f};
    Graphu64_InitializeEdge(&edge, &start, &end);
    Graphu64_NormalizeEdgeDirection(&edge);
    Test_Check(near_vector(edge.unitDirection, 0.0f, 0.6f, 0.8f, 1e-6f), "3d unit direction");
    Graphu64_NormalizeEdgeHorizontal(&edge);
    Test_Check(near_vector(edge.unitDirection, 0.0f, 0.6f * 1.25f, 1.0f, 1e-6f),
               "horizontal unit direction");
    CVector3 side = {9.0f, 0.0f, 1.0f};
    Test_Check(Graphu64_IsPointOnPositiveEdgeSide(&edge, &side) == 1, "one side of the edge");
    side.x = -9.0f;
    Test_Check(Graphu64_IsPointOnPositiveEdgeSide(&edge, &side) == 0, "the other side");

    Test_Check(Graphu64_GetTrianglePlaneHeight(NULL, 1.0f, 2.0f) == 0.0f,
               "no triangle has height 0");
    CVector3 normal = {7.0f, 7.0f, 7.0f};
    Test_Check(Graphu64_GetCachedSurfaceNormal(&normal, NULL) == &normal, "returns its output");
    Test_Check(normal.x == 0.0f && normal.z == 0.0f && normal.y != 0.0f,
               "no surface points along y");
}

int main(void) {
    test_arc_cos_domain();
    test_horizontal_angle();
    test_vertical_angle();
    test_angle_distance_and_wrap();
    test_vector_arithmetic();
    test_normalize_and_limit();
    test_projection_and_reflection();
    test_timed_steps_at_every_rate();
    test_edges_and_missing_surfaces();
    return 0;
}
