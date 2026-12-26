/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The GRAPHU64 vector helpers with zero, one, huge and non finite arguments. */
#include <math.h>

#include "COMMON/GRAPHICS_MATRIX_AND_VECTOR_MATH.H"
#include "COMMON/VECTOR4F.H"
#include "particle/GRAPHU64_PROJECTONTOCROSSNORMAL.H"
#include "test_check.h"

void Test_Math(void);
f32 Graphu64_ArcCos(f32 value);
void Graphu64_InterpolateVector(CVector3 *result, f32 t, void *a, void *b);
f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
void Graphu64_NormalizeVec3(f32 *vectorComponents);

float g_vectorVerticalAngleLowerConstants[2] = {1.0f, 0.0f};

f32 Graphu64_ArcCos(f32 value) {
    return acosf(value);
}

static bool near(f32 a, f32 b) {
    return fabsf(a - b) < 1e-5f;
}

static void test_angles(void) {
    CVector3 zero = {0.0f, 1.0f, 0.0f};
    Test_Check(Graphu64_GetHorizontalAngle(&zero) == 0.0f, "angle: no horizontal direction");
    CVector3 tiny = {1e-30f, 0.0f, 1e-30f};
    Test_Check(Graphu64_GetHorizontalAngle(&tiny) == 0.0f, "angle: a length that underflows");
    CVector3 bad = {NAN, 0.0f, 1.0f};
    Test_Check(isnan(Graphu64_GetHorizontalAngle(&bad)), "angle: not a number passes through");

    /* Only moderate and NaN angles: the wrap loop adds a turn at a time. */
    Test_Check(near(Graphu64_GetAngleDistance(0.0f, 0.0f), 0.0f), "angle: equal");
    Test_Check(near(Graphu64_GetAngleDistance(3.0f, -3.0f), 0.2831855f), "angle: across the seam");
    Test_Check(Graphu64_GetAngleDistance(100.0f * 6.2831855f, 0.0f) < 0.01f, "angle: many turns");
    Test_Check(Graphu64_GetAngleDistance(NAN, 0.0f) == 0.0f, "angle: not a number counts as no turn");
}

static void test_vectors(void) {
    f32 none[3] = {0.0f, 0.0f, 0.0f};
    Graphu64_NormalizeVec3(none);
    Test_Check(none[0] == 0.0f && none[1] == 0.0f && none[2] == 0.0f, "vector: zero stays zero");
    f32 one[3] = {0.0f, 1.0f, 0.0f};
    Graphu64_NormalizeVec3(one);
    Test_Check(one[1] == 1.0f, "vector: a unit stays");
    /* The squared length of a huge vector overflows, so the finite input collapses to zero. */
    f32 huge[3] = {1e30f, 0.0f, 0.0f};
    Graphu64_NormalizeVec3(huge);
    Test_Check(huge[0] == 0.0f, "vector: huge input");

    CVector3 a = {1.0f, 2.0f, 3.0f}, b = {5.0f, 2.0f, 7.0f}, out;
    Graphu64_InterpolateVector(&out, 0.0f, &a, &b);
    Test_Check(out.x == 1.0f && out.z == 3.0f, "curve: parameter zero");
    Graphu64_InterpolateVector(&out, 1.0f, &a, &b);
    Test_Check(out.x == 5.0f && out.z == 7.0f, "curve: parameter one");
    Graphu64_InterpolateVector(&out, NAN, &a, &b);
    Test_Check(isnan(out.x) && isnan(out.y), "curve: parameter not a number");
    Graphu64_InterpolateVector(&out, INFINITY, &a, &b);
    Test_Check(isinf(out.x) && isnan(out.y), "curve: parameter infinite, equal ends give NaN");

    Graphu64_InterpolateAtHeight(&out, &a, &b, 100.0f);
    Test_Check(out.x == 1.0f && out.y == 2.0f, "plane: a level segment gives its start");

    CVector3 up = {0.0f, 1.0f, 0.0f}, fall = {1.0f, -1.0f, 0.0f};
    Graphu64_ReflectVector(&out, &fall, &up, 1.0f);
    Test_Check(out.x == 1.0f && out.y == 1.0f, "plane: full bounce");
    Graphu64_ReflectVector(&out, &fall, &up, 0.0f);
    Test_Check(out.y == 0.0f, "plane: no bounce");

    Graphu64_ProjectOntoCrossNormal(&out, &a, &up, &up);
    Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f,
               "plane: parallel edges give no normal");
}

void Test_Math(void) {
    test_angles();
    test_vectors();
}
