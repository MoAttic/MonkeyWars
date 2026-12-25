/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Matrix and quaternion units of the engine and of com_math on singular, zero, huge and non finite
 * inputs. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MTX.H"
#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR3.H"
#include "TYPES.H"
#include "qcommon/com_math.h"
#include "test_check.h"
#include "test_matrix.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern void Graphu64_InvertAffineMatrix(f32 *out, f32 *m);
extern void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right);
extern void Graphu64_MultiplyMatrices(f32 *out, f32 *left, f32 *right);
extern void Graphu64_TransformBoundingBox(f32 m[4][4], ModelBoundingBox *box,
                                          ModelBoundingBox *out);
extern void Graphu64_ComputeViewMatrix(MatrixF *out, CVector3 *eye, CVector3 *target, CVector3 *up);
extern void GraphU64_PackFixedMatrix(f32 *src, PackedMatrixWords *dst);
extern void Graphu64_ConvertMatrixToFixed(f32 *src, PackedMatrixWords *dst);
extern void Graphu64_UnpackFixedMatrix(f32 *dst, PackedMatrixWords *src);
extern void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src);
extern void Graphu64_IdentityMatrix(void *matrix);
extern void Graphu64_ClampMatrixToFixedRange(f32 *matrix);
extern void Graphu64_TransformPoint(void *matrix, void *in, void *out);
extern void Graphu64_TransformPoints(f32 *matrix, f32 *in, f32 *out, u32 count);
extern void Graphu64_ProjectPoint(void *matrix, void *in, CVector3 *out);
extern void Graphu64_MatrixFromEulerXYZ(f32 *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_BuildAxisAngleMatrix(f32 (*matrix)[4], f32 theta, f32 x, f32 y, f32 z);
extern void BuildPitchMatrix(void *matrix, f32 angle);
extern void BuildYawMatrix(void *matrix, f32 angle);
extern void BuildRollMatrix(void *matrix, f32 angle);
extern void BuildDirectionMatrix(Mtx *matrix, CVector3 *direction);
extern void Graphu64_GetMatrixScale(void *matrix, f32 *scale);
extern void MultiplyQuaternions(void *product, void *left, void *right);
extern void Graphu64_NormalizeQuaternion(f32 *rotation);
extern void MatrixFromQuaternion(f32 *q, f32 *m);
extern void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
extern void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a,
                                                             CQuatern *b);
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *direction);

static bool near(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

static bool near_array(const float *a, const float *b, size_t count, float tolerance) {
    for (size_t i = 0; i < count; i++) {
        if (!near(a[i], b[i], tolerance)) {
            return false;
        }
    }
    return true;
}

static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
static const float affine[16] = {2.0f, 1.0f, 0.0f, 0.0f, -1.0f, 3.0f,  0.5f,  0.0f,
                                 0.0f, 2.0f, 4.0f, 0.0f, 10.0f, -5.0f, 20.0f, 1.0f};

static void test_inverse(void) {
    float m[16], inverse[16], product[16];
    memcpy(m, affine, sizeof m);
    Graphu64_InvertAffineMatrix(inverse, m);
    Graphu64_MultiplyAffineMatrices(product, m, inverse);
    Test_Check(near_array(product, identity, 16, 1e-5f), "a matrix times its inverse is identity");

    float zero[16] = {0};
    float out[16];
    memset(out, 0x7f, sizeof out);
    Graphu64_InvertAffineMatrix(out, zero);
    Test_Check(near_array(out, zero, 16, 0.0f), "the zero matrix is copied through");
    float flat[16];
    memcpy(flat, affine, sizeof flat);
    flat[8] = flat[9] = flat[10] = 0.0f;
    Graphu64_InvertAffineMatrix(out, flat);
    Test_Check(near_array(out, flat, 16, 0.0f), "a flattened basis is copied through");

    Com_Mat4 source, result, roundtrip;
    memcpy(source.elements, affine, sizeof affine);
    Test_Check(Com_Mat4InverseAffine(&result, &source), "com inverse succeeds");
    Test_Check(near_array(result.elements, inverse, 16, 1e-6f), "both inverses agree");
    Com_Mat4Multiply(&roundtrip, &source, &result);
    Test_Check(near_array(roundtrip.elements, identity, 16, 1e-5f), "com inverse round trip");
    memcpy(source.elements, flat, sizeof flat);
    Test_Check(!Com_Mat4InverseAffine(&result, &source), "com refuses a singular matrix");
    memcpy(source.elements, affine, sizeof affine);
    source.elements[0] = NAN;
    Test_Check(!Com_Mat4InverseAffine(&result, &source), "com refuses NaN");
    source.elements[0] = INFINITY;
    Test_Check(!Com_Mat4InverseAffine(&result, &source), "com refuses infinity");
}

static void test_multiply(void) {
    float m[16], id[16], out[16], full[16];
    memcpy(m, affine, sizeof m);
    Graphu64_IdentityMatrix(id);
    Test_Check(near_array(id, identity, 16, 0.0f), "identity");
    Graphu64_MultiplyAffineMatrices(out, m, id);
    Test_Check(near_array(out, affine, 16, 0.0f), "identity on the right");
    Graphu64_MultiplyMatrices(full, id, m);
    Test_Check(near_array(full, affine, 16, 0.0f), "identity on the left");
    Graphu64_MultiplyAffineMatrices(out, m, m);
    Graphu64_MultiplyMatrices(full, m, m);
    Test_Check(near_array(out, full, 16, 1e-5f), "affine and full product agree on affine input");
    Com_Mat4 a, com_identity;
    memcpy(a.elements, affine, sizeof affine);
    Com_Mat4Identity(&com_identity);
    Com_Mat4Multiply(&a, &a, &com_identity);
    Test_Check(near_array(a.elements, affine, 16, 0.0f), "com multiply may write over its input");
}

static void test_fixed_point(void) {
    float m[16], back[16];
    memcpy(m, affine, sizeof m);
    PackedMatrixWords words;
    GraphU64_PackFixedMatrix(m, &words);
    Graphu64_UnpackFixedMatrix(back, &words);
    Test_Check(near_array(back, affine, 16, 0.0f), "exact values survive 16.16");

    float hostile[16] = {NAN,       INFINITY, -INFINITY, 1e30f,    -1e30f,  32768.0f,
                         -32768.0f, -0.0f,    FLT_MIN,   -1.5f,    FLT_MAX, -FLT_MAX,
                         1e-6f,     -1e-6f,   32767.0f,  -32767.0f};
    GraphU64_PackFixedMatrix(hostile, &words);
    Graphu64_UnpackFixedMatrix(back, &words);
    Test_Check(near(back[0], 32768.0f, 0.01f) && near(back[1], 32768.0f, 0.01f),
               "NaN and infinity saturate high");
    Test_Check(back[2] == -32768.0f && back[4] == -32768.0f && back[11] == -32768.0f,
               "saturates low");
    Test_Check(back[5] > 32767.9f && back[6] == -32768.0f, "range limits");
    Test_Check(back[8] == 0.0f && back[9] == -1.5f && back[12] == 0.0f,
               "tiny values truncate to zero");

    memcpy(m, affine, sizeof m);
    m[3] = m[7] = m[11] = 9.0f;
    m[15] = 9.0f;
    Graphu64_ConvertMatrixToFixed(m, &words);
    Graphu64_ConvertMatrixToFloat(back, &words);
    Test_Check(back[3] == 0.0f && back[7] == 0.0f && back[11] == 0.0f && back[15] == 1.0f,
               "affine column is forced");
    Test_Check(near(back[0], 2.0f, 1e-4f) && near(back[5], 3.0f, 1e-4f) &&
                   near(back[14], 20.0f, 1e-4f),
               "values");

    float clamp[16] = {1e9f, -1e9f, INFINITY, -INFINITY, 32767.0f, -32767.0f, 1.0f, 0.0f};
    Graphu64_ClampMatrixToFixedRange(clamp);
    Test_Check(clamp[0] == 32767.0f && clamp[1] == -32767.0f && clamp[2] == 32767.0f &&
                   clamp[3] == -32767.0f && clamp[4] == 32767.0f && clamp[5] == -32767.0f &&
                   clamp[6] == 1.0f,
               "clamp to the fixed range");
}

static void test_points(void) {
    float m[16];
    memcpy(m, affine, sizeof m);
    float in[6] = {0, 0, 0, 1, 0, 0};
    float out[7] = {0, 0, 0, 0, 0, 0, 123.0f};
    Graphu64_TransformPoints(m, in, out, 2);
    Test_Check(out[0] == 10.0f && out[1] == -5.0f && out[2] == 20.0f && out[3] == 12.0f &&
                   out[4] == -4.0f,
               "points");
    Test_Check(out[6] == 123.0f, "nothing past the count is written");
    Graphu64_TransformPoints(m, NULL, NULL, 0);

    CVector3 p = {1.0f, 2.0f, 3.0f}, q, r;
    Graphu64_TransformPoint(m, &p, &q);
    Com_Mat4 com;
    memcpy(com.elements, affine, sizeof affine);
    Com_Vec3 c = Com_Mat4Point(&com, (Com_Vec3){1.0f, 2.0f, 3.0f});
    Test_Check(q.x == c.x && q.y == c.y && q.z == c.z, "both point transforms agree");
    Graphu64_ProjectPoint(m, &p, &r);
    Test_Check(r.x == q.x && r.y == q.y && r.z == q.z, "w of 1 projects like a transform");
    m[15] = 0.0f;
    Graphu64_ProjectPoint(m, &p, &r);
    Test_Check(isfinite(r.x) && isfinite(r.y) && isfinite(r.z), "w of 0 does not divide");

    float rows[4][4];
    memcpy(rows, affine, sizeof rows);
    ModelBoundingBox box = {{-1, -2, -3}, {1, 2, 3}}, moved;
    Graphu64_TransformBoundingBox(rows, &box, &moved);
    Com_Bounds bounds = {{-1, -2, -3}, {1, 2, 3}}, com_moved;
    Com_Mat4Bounds(&com_moved, &com, &bounds);
    Test_Check(moved.min[0] == com_moved.min.x && moved.min[1] == com_moved.min.y &&
                   moved.min[2] == com_moved.min.z && moved.max[0] == com_moved.max.x &&
                   moved.max[1] == com_moved.max.y && moved.max[2] == com_moved.max.z,
               "both box transforms agree");
    for (int i = 0; i < 3; i++) {
        Test_Check(moved.min[i] <= moved.max[i], "box stays ordered");
    }
}

static bool orthonormal(const float *m, float tolerance) {
    for (size_t a = 0; a < 3; a++) {
        for (size_t b = 0; b < 3; b++) {
            float dot =
                m[a * 4] * m[b * 4] + m[a * 4 + 1] * m[b * 4 + 1] + m[a * 4 + 2] * m[b * 4 + 2];
            if (!near(dot, a == b ? 1.0f : 0.0f, tolerance)) {
                return false;
            }
        }
    }
    return true;
}

static void test_rotations_at_huge_angles(void) {
    static const float angles[] = {0.0f,       -0.0f, FLT_TRUE_MIN, 3.14159274f, -3.14159274f,
                                   6.2831855f, 1e7f,  -1e20f,       FLT_MAX,     -FLT_MAX};
    for (size_t i = 0; i < sizeof angles / sizeof *angles; i++) {
        float a = angles[i];
        float m[16];
        BuildPitchMatrix(m, a);
        Test_Check(orthonormal(m, 1e-5f), "pitch is a rotation");
        BuildYawMatrix(m, a);
        Test_Check(orthonormal(m, 1e-5f), "yaw is a rotation");
        BuildRollMatrix(m, a);
        Test_Check(orthonormal(m, 1e-5f), "roll is a rotation");
        Graphu64_MatrixFromEulerXYZ(m, a, -a, a);
        Test_Check(orthonormal(m, 1e-5f), "euler is a rotation");
        float rows[4][4];
        Graphu64_BuildAxisAngleMatrix(rows, a, 0.0f, 0.6f, 0.8f);
        Test_Check(orthonormal(&rows[0][0], 1e-5f), "axis angle is a rotation");
        Com_Mat4 turn;
        Com_Mat4RotateY(&turn, a);
        Test_Check(orthonormal(turn.elements, 1e-5f), "com rotate is a rotation");
    }
}

static void test_scale_and_direction(void) {
    float zero[16] = {0};
    float scale[3] = {-1, -1, -1};
    Graphu64_GetMatrixScale(zero, scale);
    Test_Check(scale[0] == 0.0f && scale[1] == 0.0f && scale[2] == 0.0f,
               "zero matrix has zero scale");

    static const float directions[][3] = {{0, 1, 0},  {0, -1, 0},         {1, 0, 0},
                                          {0, 0, -1}, {0.6f, 0.0f, 0.8f}, {0.36f, 0.48f, 0.8f}};
    for (size_t i = 0; i < sizeof directions / sizeof *directions; i++) {
        CVector3 direction = {directions[i][0], directions[i][1], directions[i][2]};
        float m[16];
        BuildDirectionMatrix((Mtx *)m, &direction);
        Test_Check(orthonormal(m, 1e-5f), "direction matrix is a rotation, the poles included");
        Test_Check(near(m[8], direction.x, 1e-6f) && near(m[9], direction.y, 1e-6f) &&
                       near(m[10], direction.z, 1e-6f),
                   "the third row is the direction");
    }
    CVector3 none = {0, 0, 0};
    float m[16];
    BuildDirectionMatrix((Mtx *)m, &none);
    for (int i = 0; i < 16; i++) {
        Test_Check(isfinite(m[i]), "a zero direction gives no NaN");
    }
}

static void test_view_and_projection_at_every_size(void) {
    CVector3 eye = {1, 2, 3}, up = {0, 1, 0};
    MatrixF view;
    Graphu64_ComputeViewMatrix(&view, &eye, &eye, &up);
    Test_Check(orthonormal(&view.m[0][0], 1e-5f), "eye on target falls back to a rotation");
    CVector3 target = {4, 2, -1};
    Graphu64_ComputeViewMatrix(&view, &eye, &target, &up);
    Test_Check(orthonormal(&view.m[0][0], 1e-5f), "view is a rotation");

    Com_Mat4 look;
    Com_Vec3 origin = {0, 0, 0}, ahead = {0, 0, -1}, above = {0, 1, 0};
    Test_Check(Com_Mat4LookAt(&look, origin, ahead, above), "look ahead");
    Test_Check(near_array(look.elements, identity, 16, 1e-6f), "looking down -z is identity");
    Test_Check(!Com_Mat4LookAt(&look, origin, origin, above), "eye on target is refused");
    Test_Check(!Com_Mat4LookAt(&look, origin, above, above), "up along the view is refused");
    Test_Check(!Com_Mat4LookAt(&look, origin, ahead, origin), "zero up is refused");
    Test_Check(!Com_Mat4LookAt(&look, origin, (Com_Vec3){NAN, 0, 0}, above),
               "NaN target is refused");

    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT + 1; i++) {
        float width = i < TEST_MATRIX_SIZE_COUNT ? (float)test_matrix_sizes[i].width : 1.0f;
        float height = i < TEST_MATRIX_SIZE_COUNT ? (float)test_matrix_sizes[i].height : 1.0f;
        Com_Mat4 p;
        Test_Check(Com_Mat4Perspective(&p, 60.0f, width / height, 0.1f, 1000.0f),
                   "perspective at every size");
        Test_Check(near(p.elements[5] / p.elements[0], width / height, 1e-4f), "aspect is kept");
        for (int e = 0; e < 16; e++) {
            Test_Check(isfinite(p.elements[e]), "perspective is finite");
        }
    }
    Com_Mat4 p;
    static const float bad[][4] = {{0, 1, 1, 2},    {180, 1, 1, 2},       {-1, 1, 1, 2},
                                   {60, 0, 1, 2},   {60, -1, 1, 2},       {60, 1, 0, 2},
                                   {60, 1, 2, 2},   {60, 1, 3, 2},        {NAN, 1, 1, 2},
                                   {60, NAN, 1, 2}, {60, 1, INFINITY, 2}, {60, 1, 1, INFINITY}};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) {
        Test_Check(!Com_Mat4Perspective(&p, bad[i][0], bad[i][1], bad[i][2], bad[i][3]),
                   "bad frustum is refused");
    }
}

static void test_planes_bounds_and_acos(void) {
    Com_Plane plane;
    Com_Vec3 a = {0, 0, 0}, b = {1, 0, 0}, c = {0, 1, 0};
    Test_Check(Com_PlaneFromPoints(&plane, a, b, c) && near(fabsf(plane.normal.z), 1.0f, 1e-6f),
               "plane");
    Test_Check(!Com_PlaneFromPoints(&plane, a, a, a), "one point is no plane");
    Test_Check(!Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){2, 0, 0}), "a line is no plane");
    Test_Check(!Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){INFINITY, 0, 0}),
               "infinity is no plane");

    Com_Bounds bounds = {{9, 9, 9}, {9, 9, 9}};
    Com_PointBounds(&bounds, NULL, 0);
    Test_Check(bounds.min.x == 0 && bounds.max.z == 0, "no points give an empty box");
    Com_Vec3 points[2] = {{NAN, 1, -1}, {2, -1, 1}};
    Com_PointBounds(&bounds, points, 1);
    Test_Check(bounds.min.y == 1 && bounds.max.y == 1, "one point");
    Com_PointBounds(&bounds, points, 2);
    Test_Check(bounds.min.x == 2 && bounds.max.x == 2 && bounds.min.y == -1, "NaN is skipped");

    for (int i = -1000; i <= 1000; i++) {
        float x = (float)i / 1000.0f;
        Test_Check(near(Com_Acos(x), acosf(x), 0.05f), "com acos follows acos");
    }
    Test_Check(isnan(Com_Acos(NAN)) && isnan(Com_Acos(INFINITY)) && isnan(Com_Acos(-INFINITY)),
               "non finite");
    Test_Check(Com_Acos(5.0f) == 0.0f && near(Com_Acos(-5.0f), 3.14159274f, 1e-6f), "clamped");
}

static void test_quaternions(void) {
    float a[4] = {0.5f, 0.5f, 0.5f, 0.5f};
    float b[4] = {0.0f, 0.70710677f, 0.0f, 0.70710677f};
    float engine[4];
    MultiplyQuaternions(engine, a, b);
    /* The engine product takes its factors in the reverse order of the com_math one. */
    Com_Quat com =
        Com_QuatMultiply((Com_Quat){b[0], b[1], b[2], b[3]}, (Com_Quat){a[0], a[1], a[2], a[3]});
    Test_Check(near_array(engine, (const float[]){com.x, com.y, com.z, com.w}, 4, 1e-6f),
               "products agree");
    float m[16];
    Com_Mat4 cm;
    MatrixFromQuaternion(a, m);
    Com_QuatMatrix(&cm, (Com_Quat){a[0], a[1], a[2], a[3]});
    Test_Check(near_array(m, cm.elements, 16, 1e-6f), "quaternion matrices agree");
    Test_Check(orthonormal(m, 1e-6f), "unit quaternion gives a rotation");

    float zero[4] = {0};
    Graphu64_NormalizeQuaternion(zero);
    Test_Check(zero[0] == 0 && zero[1] == 0 && zero[2] == 0 && zero[3] == 0,
               "zero quaternion stays zero");
    float long_one[4] = {0, 0, 3, 4};
    Graphu64_NormalizeQuaternion(long_one);
    Test_Check(near(long_one[2], 0.6f, 1e-6f) && near(long_one[3], 0.8f, 1e-6f), "unit quaternion");

    CQuatern from = {0, 0, 0, 1};
    CQuatern to = {0, 0, 1, 0};
    CQuatern flipped = {0, 0, 0, -1};
    CQuatern out;
    void (*const blends[])(CQuatern *, f32, CQuatern *, CQuatern *) = {
        Graphu64_InterpolateQuaternionArc, Graphu64_InterpolateQuaternionWithLinearFallback};
    for (size_t k = 0; k < 2; k++) {
        blends[k](&out, 0.0f, &from, &to);
        Test_Check(near(out.w, 1.0f, 2e-3f) && near(out.z, 0.0f, 2e-3f), "amount 0 is the start");
        blends[k](&out, 1.0f, &from, &to);
        Test_Check(near(out.w, 0.0f, 2e-3f) && near(out.z, 1.0f, 2e-3f), "amount 1 is the end");
        blends[k](&out, 0.5f, &from, &to);
        Test_Check(near(out.w * out.w + out.z * out.z, 1.0f, 3e-3f), "the middle is unit length");
        blends[k](&out, 0.5f, &from, &from);
        Test_Check(near(out.w, 1.0f, 1e-6f), "equal ends");
        blends[k](&out, 0.5f, &from, &flipped);
        Test_Check(near(fabsf(out.w), 1.0f, 1e-6f), "q and -q are one rotation");
    }

    static const float directions[][3] = {{0, 0, 0}, {0, 0, 1},   {0, 0, -1},          {1, 0, 0},
                                          {0, 1, 0}, {3, -4, 12}, {FLT_TRUE_MIN, 0, 0}};
    for (size_t i = 0; i < sizeof directions / sizeof *directions; i++) {
        CVector3 d = {directions[i][0], directions[i][1], directions[i][2]};
        CQuatern q = Graphu64_BuildDirectionQuaternion(&d);
        Test_Check(near(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w, 1.0f, 3e-3f),
                   "direction quaternion is unit");
    }
}

int main(void) {
    test_inverse();
    test_multiply();
    test_fixed_point();
    test_points();
    test_rotations_at_huge_angles();
    test_scale_and_direction();
    test_view_and_projection_at_every_size();
    test_planes_bounds_and_acos();
    test_quaternions();
    return 0;
}
