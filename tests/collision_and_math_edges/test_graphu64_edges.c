/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the vector, angle, quaternion, matrix and projection helpers: zero vectors, unit
 * axes, identity and orthogonal matrices, antipodal quaternions, angles across the wrap and very
 * large and very small scales. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MTX.H"
#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/SHAREDPLAYER.H"
#include "test_check.h"

#include <math.h>
#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

extern void Graphu64_NormalizeVec3(f32 *v);
extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern void *Graphu64_ReflectVector(CVector3 *out, CVector3 *in, CVector3 *normal, f32 bounce);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern f32 Graphu64_GetVerticalAngle(f32 *delta);
extern f32 Graphu64_GetAngleDistance(f32 target, f32 current);
extern void Graphu64_WrapPeriodicValue(f32 *value);
extern f32 Graphu64_GetWrappedDifference(f32 first, f32 second);
extern f32 Graphu64_InterpolateWrappedValue(f32 fraction, f32 first, f32 second);
extern f32 Graphu64_NegateWrappedValue(f32 value);
extern f32 Graphu64_GetNegatedWrappedDifference(f32 a, f32 b);
extern f32 Graphu64_ArcCos(f32 cosine);
extern s32 Graphu64_LimitVectorLength(f32 *v, f32 maximum);
extern CVector3 Graphu64_ProjectVectorPreservingLength(CVector3 *v, CVector3 *normal);
extern CVector3 *Graphu64_ProjectOntoCrossNormal(CVector3 *out, CVector3 *value, CVector3 *a,
                                                 CVector3 *b);
extern void MultiplyQuaternions(void *out, void *left, void *right);
extern void Graphu64_NormalizeQuaternion(f32 *q);
extern void MatrixFromQuaternion(f32 *q, f32 *m);
extern void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
extern void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a,
                                                             CQuatern *b);
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *direction);
extern void Graphu64_IdentityMatrix(void *m);
extern void Graphu64_BuildTranslationMatrix(void *m, f32 x, f32 y, f32 z);
extern void Graphu64_BuildScaleMatrix(void *m, f32 x, f32 y, f32 z);
extern void Graphu64_BuildAxisAngleMatrix(f32 (*m)[4], f32 theta, f32 x, f32 y, f32 z);
extern void Graphu64_MatrixFromEulerXYZ(f32 *m, f32 x, f32 y, f32 z);
extern void Graphu64_MultiplyMatrices(f32 *out, f32 *left, f32 *right);
extern void Graphu64_InvertAffineMatrix(f32 *out, f32 *m);
extern void Graphu64_TransformPoint(void *m, void *in, void *out);
extern void Graphu64_TransformDirection(void *m, void *in, void *out);
extern void Graphu64_TransformDirectionTranspose(void *m, void *in, void *out);
extern void Graphu64_ProjectPoint(void *m, void *in, CVector3 *out);
extern void Graphu64_TransformBoundingBox(f32 m[4][4], ModelBoundingBox *box,
                                          ModelBoundingBox *out);
extern void Graphu64_BuildPlaneProjectionMatrix(void *m, void *direction, f32 plane);
extern void Graphu64_BuildLookAtMatrix(float m[4][4], float xEye, float yEye, float zEye, float xAt,
                                       float yAt, float zAt, float xUp, float yUp, float zUp);
extern void Graphu64_ComputeViewMatrix(MatrixF *m, CVector3 *eye, CVector3 *target, CVector3 *up);
extern void GraphU64_PackFixedMatrix(f32 *src, PackedMatrixWords *dst);
extern void Graphu64_UnpackFixedMatrix(f32 *dst, PackedMatrixWords *src);

#define PI 3.1415927f
#define HALF_PI 1.5707964f
#define ROOT_HALF 0.70710677f

static const f32 identity[16] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
                                 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f};

static bool near(f32 value, f32 expected) {
    return fabsf(value - expected) < 0.001f;
}

static bool vector_is(CVector3 v, CVector3 expected) {
    return near(v.x, expected.x) && near(v.y, expected.y) && near(v.z, expected.z);
}

static bool quaternion_is(CQuatern q, CQuatern expected) {
    return near(q.x, expected.x) && near(q.y, expected.y) && near(q.z, expected.z) &&
           near(q.w, expected.w);
}

static bool matrix_is(const f32 *m, const f32 *expected) {
    for (int i = 0; i < 16; i++) {
        if (!near(m[i], expected[i])) {
            return false;
        }
    }
    return true;
}

static bool all_finite(const f32 *m) {
    for (int i = 0; i < 16; i++) {
        if (!isfinite(m[i])) {
            return false;
        }
    }
    return true;
}

static void test_vectors(void) {
    CVector3 x = {1.0f, 0.0f, 0.0f};
    CVector3 y = {0.0f, 1.0f, 0.0f};
    CVector3 z = {0.0f, 0.0f, 1.0f};
    CVector3 zero = {0.0f, 0.0f, 0.0f};
    CVector3 out;

    Graphu64_CrossVectors(&out, &x, &y);
    Test_Check(vector_is(out, z), "x cross y is z");
    Graphu64_CrossVectors(&out, &x, &x);
    Test_Check(vector_is(out, zero), "a vector crossed with itself is zero");

    out = zero;
    Graphu64_NormalizeVec3(&out.x);
    Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f, "the zero vector stays zero");
    out = (CVector3){0.0f, -1.0e18f, 0.0f};
    Graphu64_NormalizeVec3(&out.x);
    Test_Check(vector_is(out, (CVector3){0.0f, -1.0f, 0.0f}), "a huge vector normalises");
    out = (CVector3){0.0f, 0.0f, 1.0e-18f};
    Graphu64_NormalizeVec3(&out.x);
    Test_Check(vector_is(out, z), "a tiny vector normalises");

    out = zero;
    Test_Check(Graphu64_LimitVectorLength(&out.x, 0.0f) == 0, "zero is within a zero limit");
    out = (CVector3){3.0f, 4.0f, 0.0f};
    Test_Check(Graphu64_LimitVectorLength(&out.x, 5.0f) == 0, "the limit itself is kept");
    Test_Check(Graphu64_LimitVectorLength(&out.x, 1.0f) == 1 &&
                   vector_is(out, (CVector3){0.6f, 0.8f, 0.0f}),
               "a longer vector is cut to the limit");

    CVector3 falling = {1.0f, -1.0f, 0.0f};
    (void)Graphu64_ReflectVector(&out, &falling, &y, 1.0f);
    Test_Check(vector_is(out, (CVector3){1.0f, 1.0f, 0.0f}), "a full bounce mirrors");
    (void)Graphu64_ReflectVector(&out, &falling, &y, 0.0f);
    Test_Check(vector_is(out, x), "no bounce slides along the plane");

    out = Graphu64_ProjectVectorPreservingLength(&y, &y);
    Test_Check(vector_is(out, zero), "a vector along the normal projects to zero");
    out = Graphu64_ProjectVectorPreservingLength(&falling, &y);
    Test_Check(vector_is(out, (CVector3){1.4142135f, 0.0f, 0.0f}), "the length is kept");

    CVector3 value = {2.0f, 3.0f, 4.0f};
    (void)Graphu64_ProjectOntoCrossNormal(&out, &value, &x, &y);
    Test_Check(vector_is(out, (CVector3){0.0f, 0.0f, 4.0f}), "onto the normal of the xy plane");
    (void)Graphu64_ProjectOntoCrossNormal(&out, &value, &x, &x);
    Test_Check(vector_is(out, zero), "parallel edges give no normal");
}

static void test_angles(void) {
    CVector3 direction = {0.0f, 0.0f, 0.0f};

    Test_Check(Graphu64_GetHorizontalAngle(&direction) == 0.0f, "zero has heading 0");
    direction = (CVector3){0.0f, 7.0f, 0.0f};
    Test_Check(Graphu64_GetHorizontalAngle(&direction) == 0.0f, "straight up has heading 0");
    direction = (CVector3){0.0f, 0.0f, -1.0f};
    Test_Check(near(Graphu64_GetHorizontalAngle(&direction), 0.0f), "heading of -z");
    direction = (CVector3){0.0f, 0.0f, 1.0f};
    Test_Check(near(Graphu64_GetHorizontalAngle(&direction), -PI), "heading of +z");
    direction = (CVector3){1.0f, 0.0f, 0.0f};
    Test_Check(near(Graphu64_GetHorizontalAngle(&direction), -HALF_PI), "heading of +x");
    direction = (CVector3){-1.0e-15f, 0.0f, 0.0f};
    Test_Check(near(Graphu64_GetHorizontalAngle(&direction), HALF_PI), "heading of a tiny -x");

    direction = (CVector3){0.0f, 0.0f, 0.0f};
    Test_Check(Graphu64_GetVerticalAngle(&direction.x) == 0.0f, "zero has no elevation");
    direction = (CVector3){0.0f, 1.0f, 0.0f};
    Test_Check(near(Graphu64_GetVerticalAngle(&direction.x), -HALF_PI), "elevation of +y");
    direction = (CVector3){0.0f, -1.0f, 0.0f};
    Test_Check(near(Graphu64_GetVerticalAngle(&direction.x), HALF_PI), "elevation of -y");

    Test_Check(near(Graphu64_ArcCos(1.0f), 0.0f), "arc cosine of 1");
    Test_Check(near(Graphu64_ArcCos(0.0f), HALF_PI), "arc cosine of 0");
    Test_Check(near(Graphu64_ArcCos(-1.0f), PI), "arc cosine of -1");
    Test_Check(near(Graphu64_ArcCos(1.01f), 0.0f), "rounding past 1 is held at 0");
    Test_Check(near(Graphu64_ArcCos(-1.01f), PI), "rounding past -1 is held at pi");

    Test_Check(near(Graphu64_GetAngleDistance(PI - 0.1f, -PI + 0.1f), 0.2f),
               "distance across the wrap");
    Test_Check(near(Graphu64_GetAngleDistance(-2.0f * PI + 0.25f, 2.0f * PI), 0.25f),
               "whole turns do not count");
    Test_Check(near(Graphu64_GetAngleDistance(0.0f, PI), PI), "opposite headings");

    f32 angle = PI;
    Graphu64_WrapPeriodicValue(&angle);
    Test_Check(angle == -PI, "pi wraps to -pi");
    Graphu64_WrapPeriodicValue(&angle);
    Test_Check(angle == -PI, "-pi stays");
    angle = -2.0f * PI;
    Graphu64_WrapPeriodicValue(&angle);
    Test_Check(near(angle, 0.0f), "a whole turn wraps to 0");

    Test_Check(near(Graphu64_GetWrappedDifference(PI - 0.1f, -PI + 0.1f), -0.2f),
               "signed difference across the wrap");
    Test_Check(near(Graphu64_GetWrappedDifference(-PI + 0.1f, PI - 0.1f), 0.2f),
               "signed difference the other way");
    Test_Check(near(fabsf(Graphu64_InterpolateWrappedValue(0.5f, PI - 0.1f, -PI + 0.1f)), PI),
               "halfway goes the short way");
    Test_Check(near(Graphu64_NegateWrappedValue(3.0f * HALF_PI), HALF_PI), "negate after wrap");
    Test_Check(near(Graphu64_GetNegatedWrappedDifference(PI - 0.1f, -PI + 0.1f), 0.2f),
               "negated difference across the wrap");
}

static void test_quaternions(void) {
    CQuatern one = {0.0f, 0.0f, 0.0f, 1.0f};
    CQuatern minus_one = {0.0f, 0.0f, 0.0f, -1.0f};
    CQuatern half_turn = {0.0f, 0.0f, 1.0f, 0.0f};
    CQuatern quarter_turn = {0.0f, 0.0f, ROOT_HALF, ROOT_HALF};
    CQuatern inverse = {0.0f, 0.0f, -ROOT_HALF, ROOT_HALF};
    CQuatern out = {0.0f, 0.0f, 0.0f, 0.0f};

    Graphu64_NormalizeQuaternion(&out.x);
    Test_Check(out.x == 0.0f && out.y == 0.0f && out.z == 0.0f && out.w == 0.0f,
               "the zero quaternion stays zero");
    out.w = 1.0e18f;
    Graphu64_NormalizeQuaternion(&out.x);
    Test_Check(quaternion_is(out, one), "a huge quaternion normalises");

    MultiplyQuaternions(&out, &quarter_turn, &one);
    Test_Check(quaternion_is(out, quarter_turn), "one is neutral");
    MultiplyQuaternions(&out, &quarter_turn, &inverse);
    Test_Check(quaternion_is(out, one), "a rotation times its inverse is one");

    f32 m[16];
    f32 other[16];
    MatrixFromQuaternion(&one.x, m);
    Test_Check(matrix_is(m, identity), "one is the identity matrix");
    MatrixFromQuaternion(&quarter_turn.x, m);
    CQuatern negated = {0.0f, 0.0f, -ROOT_HALF, -ROOT_HALF};
    MatrixFromQuaternion(&negated.x, other);
    Test_Check(matrix_is(m, other), "antipodal quaternions are one rotation");

    Graphu64_InterpolateQuaternionWithLinearFallback(&out, 0.5f, &one, &minus_one);
    Test_Check(quaternion_is(out, one), "antipodes blend to themselves");
    Graphu64_InterpolateQuaternionArc(&out, 0.5f, &one, &minus_one);
    Test_Check(quaternion_is(out, one), "antipodes blend to themselves on the arc");
    Graphu64_InterpolateQuaternionWithLinearFallback(&out, 0.5f, &one, &half_turn);
    Test_Check(quaternion_is(out, quarter_turn), "halfway to a half turn");
    Graphu64_InterpolateQuaternionArc(&out, 0.5f, &one, &half_turn);
    Test_Check(quaternion_is(out, quarter_turn), "halfway to a half turn on the arc");
    Graphu64_InterpolateQuaternionArc(&out, 0.0f, &quarter_turn, &half_turn);
    Test_Check(quaternion_is(out, quarter_turn), "the arc starts at the first");
    Graphu64_InterpolateQuaternionArc(&out, 1.0f, &quarter_turn, &half_turn);
    Test_Check(quaternion_is(out, half_turn), "the arc ends at the second");

    CVector3 direction = {0.0f, 0.0f, 0.0f};
    Test_Check(quaternion_is(Graphu64_BuildDirectionQuaternion(&direction), one),
               "no direction gives no rotation");
    direction.z = 1.0e-15f;
    Test_Check(quaternion_is(Graphu64_BuildDirectionQuaternion(&direction), one),
               "+z gives no rotation");
    direction = (CVector3){1.0e15f, 0.0f, 0.0f};
    Test_Check(quaternion_is(Graphu64_BuildDirectionQuaternion(&direction),
                             (CQuatern){0.0f, ROOT_HALF, 0.0f, ROOT_HALF}),
               "+x is a quarter turn about y");
}

static void test_matrices(void) {
    f32 m[16];
    f32 other[16];
    f32 out[16];
    CVector3 point = {1.0f, 2.0f, 3.0f};
    CVector3 moved;

    Graphu64_IdentityMatrix(m);
    Test_Check(matrix_is(m, identity), "identity");
    Graphu64_TransformPoint(m, &point, &moved);
    Test_Check(vector_is(moved, point), "identity moves nothing");
    Graphu64_MatrixFromEulerXYZ(m, 0.0f, 0.0f, 0.0f);
    Test_Check(matrix_is(m, identity), "no turn about any axis");
    Graphu64_BuildAxisAngleMatrix((f32(*)[4])m, 0.0f, 0.0f, 0.0f, 1.0f);
    Test_Check(matrix_is(m, identity), "a zero angle");

    Graphu64_BuildAxisAngleMatrix((f32(*)[4])m, HALF_PI, 0.0f, 0.0f, 1.0f);
    CVector3 x = {1.0f, 0.0f, 0.0f};
    Graphu64_TransformDirection(m, &x, &moved);
    Test_Check(vector_is(moved, (CVector3){0.0f, 1.0f, 0.0f}), "a quarter turn takes x to y");

    Graphu64_MatrixFromEulerXYZ(m, 0.3f, -1.1f, 2.5f);
    CVector3 turned;
    Graphu64_TransformDirection(m, &point, &turned);
    Graphu64_TransformDirectionTranspose(m, &turned, &moved);
    Test_Check(vector_is(moved, point), "the transpose undoes a rotation");
    Graphu64_InvertAffineMatrix(other, m);
    Graphu64_MultiplyMatrices(out, m, other);
    Test_Check(matrix_is(out, identity), "a rotation times its inverse");

    Graphu64_BuildTranslationMatrix(m, 4.0f, -5.0f, 6.0f);
    Graphu64_TransformDirection(m, &point, &moved);
    Test_Check(vector_is(moved, point), "a direction ignores translation");
    Graphu64_InvertAffineMatrix(other, m);
    Test_Check(other[12] == -4.0f && other[13] == 5.0f && other[14] == -6.0f,
               "the inverse translation");

    for (int pass = 0; pass < 2; pass++) {
        f32 scale = pass == 0 ? 1.0e10f : 1.0e-10f;
        Graphu64_BuildScaleMatrix(m, scale, scale, scale);
        Graphu64_InvertAffineMatrix(other, m);
        Graphu64_MultiplyMatrices(out, m, other);
        Test_Check(matrix_is(out, identity), "a huge or tiny scale inverts");
    }
    Graphu64_BuildScaleMatrix(m, 2.0f, 0.0f, 2.0f);
    Graphu64_InvertAffineMatrix(other, m);
    Test_Check(matrix_is(other, m), "a singular matrix is copied");

    Graphu64_MatrixFromEulerXYZ(m, 0.0f, 0.0f, HALF_PI);
    ModelBoundingBox box = {{1.0f, 2.0f, 3.0f}, {4.0f, 5.0f, 6.0f}};
    ModelBoundingBox turned_box;
    Graphu64_TransformBoundingBox((f32(*)[4])m, &box, &turned_box);
    Test_Check(near(turned_box.min[0], -5.0f) && near(turned_box.max[0], -2.0f) &&
                   near(turned_box.min[1], 1.0f) && near(turned_box.max[1], 4.0f) &&
                   near(turned_box.min[2], 3.0f) && near(turned_box.max[2], 6.0f),
               "a turned box stays ordered");
}

static void test_projections(void) {
    f32 m[16];
    CVector3 up = {0.0f, 1.0f, 0.0f};
    CVector3 point = {1.0f, 9.0f, 2.0f};
    CVector3 out;

    Graphu64_BuildPlaneProjectionMatrix(m, &up, 5.0f);
    Graphu64_TransformPoint(m, &point, &out);
    Test_Check(vector_is(out, (CVector3){1.0f, 5.0f, 2.0f}), "straight down onto a height");
    CVector3 slant = {1.0f, 1.0f, 0.0f};
    Graphu64_BuildPlaneProjectionMatrix(m, &slant, 0.0f);
    point = (CVector3){3.0f, 2.0f, 0.0f};
    Graphu64_TransformPoint(m, &point, &out);
    Test_Check(vector_is(out, (CVector3){1.0f, 0.0f, 0.0f}), "along a slanted ray");

    Graphu64_IdentityMatrix(m);
    m[15] = 2.0f;
    Graphu64_ProjectPoint(m, &point, &out);
    Test_Check(vector_is(out, (CVector3){1.5f, 1.0f, 0.0f}), "w divides the point");
    m[15] = 0.0f;
    Graphu64_ProjectPoint(m, &point, &out);
    Test_Check(vector_is(out, point), "a zero w leaves the point undivided");

    f32 view[4][4];
    Graphu64_BuildLookAtMatrix(view, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 1.0f, 0.0f);
    Test_Check(matrix_is(&view[0][0], identity), "looking along -z with y up");
    Graphu64_BuildLookAtMatrix(view, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f);
    Test_Check(all_finite(&view[0][0]), "an up vector along the view stays finite");

    MatrixF camera;
    CVector3 eye = {0.0f, 0.0f, 0.0f};
    CVector3 above = {0.0f, 1.0f, 0.0f};
    Graphu64_ComputeViewMatrix(&camera, &eye, &eye, &up);
    Test_Check(all_finite(&camera.m[0][0]), "an eye on its target stays finite");
    Graphu64_ComputeViewMatrix(&camera, &eye, &above, &up);
    Test_Check(all_finite(&camera.m[0][0]), "looking straight up stays finite");
}

static void test_fixed_point(void) {
    f32 m[16];
    f32 back[16];
    PackedMatrixWords words;

    memcpy(m, identity, sizeof m);
    m[12] = -1.5f;
    m[13] = 1.0e9f;
    m[14] = -1.0e9f;
    m[1] = 1.0e-9f;
    GraphU64_PackFixedMatrix(m, &words);
    Graphu64_UnpackFixedMatrix(back, &words);
    Test_Check(back[0] == 1.0f && back[12] == -1.5f, "exact values round trip");
    Test_Check(near(back[13], 32768.0f) && near(back[14], -32768.0f), "huge values saturate");
    Test_Check(back[1] == 0.0f, "a tiny value truncates to 0");
}

int main(void) {
    test_vectors();
    test_angles();
    test_quaternions();
    test_matrices();
    test_projections();
    test_fixed_point();
    puts("graphu64_edges: ok");
    return 0;
}
