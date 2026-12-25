/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of qcommon/com_math.h: zero, negative, subnormal, FLT_MAX, NaN, infinity and angle
 * wrap. */
#include "qcommon/com_math.h"
#include "test_check.h"
#include <float.h>
#include <math.h>

static const float PI = 3.14159265f;

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 0.0001f;
}

static bool vec_near(Com_Vec3 v, float x, float y, float z) {
    return near_to(v.x, x) && near_to(v.y, y) && near_to(v.z, z);
}

static bool same_matrix(const Com_Mat4 *a, const Com_Mat4 *b) {
    for (int i = 0; i < 16; ++i)
        if (!near_to(a->elements[i], b->elements[i]))
            return false;
    return true;
}

static Com_Mat4 filled(float value) {
    Com_Mat4 matrix;
    for (int i = 0; i < 16; ++i)
        matrix.elements[i] = value;
    return matrix;
}

static bool untouched(const Com_Mat4 *matrix) {
    const Com_Mat4 sentinel = filled(7.0f);
    return same_matrix(matrix, &sentinel);
}

static Com_Mat4 scaled(float x, float y, float z) {
    Com_Mat4 matrix;
    Com_Mat4Identity(&matrix);
    matrix.elements[0] = x;
    matrix.elements[5] = y;
    matrix.elements[10] = z;
    return matrix;
}

static void test_acos(void) {
    Test_Check(near_to(Com_Acos(0.0f), PI / 2.0f) && near_to(Com_Acos(-0.0f), PI / 2.0f),
               "both zeros are a right angle");
    Test_Check(near_to(Com_Acos(FLT_TRUE_MIN), PI / 2.0f) &&
                   near_to(Com_Acos(-FLT_TRUE_MIN), PI / 2.0f),
               "a subnormal cosine is a right angle");
    Test_Check(Com_Acos(1.0f) == 0.0f && near_to(Com_Acos(-1.0f), PI), "the ends of the domain");
    /* A dot product of unit vectors can land one step outside the domain. */
    Test_Check(Com_Acos(nextafterf(1.0f, 2.0f)) == 0.0f &&
                   near_to(Com_Acos(nextafterf(-1.0f, -2.0f)), PI),
               "just outside the domain clamps");
    Test_Check(Com_Acos(FLT_MAX) == 0.0f && near_to(Com_Acos(-FLT_MAX), PI),
               "the largest floats clamp");
    Test_Check(isnan(Com_Acos(NAN)) && isnan(Com_Acos(INFINITY)) && isnan(Com_Acos(-INFINITY)),
               "a cosine that is not finite gives NaN");
    float previous = Com_Acos(-1.0f);
    for (int i = -2000; i <= 2000; ++i) {
        const float cosine = (float)i / 2000.0f;
        const float angle = Com_Acos(cosine);
        /* The samples are widest apart from the true curve in the last interval before 1. */
        Test_Check(angle <= previous + 0.000001f && angle >= 0.0f && angle <= PI + 0.000001f,
                   "the angle falls as the cosine rises and stays in 0 to pi");
        Test_Check(fabsf(angle - acosf(cosine)) < 0.01f, "the table stays near the curve");
        Test_Check(near_to(angle + Com_Acos(-cosine), PI), "the two signs add to pi");
        previous = angle;
    }
    for (int i = 0; i <= 1023; ++i) {
        const float cosine = (float)i / 1023.0f;
        Test_Check(near_to(Com_Acos(cosine), acosf(cosine)),
                   "every sample of the table matches the curve");
    }
}

static void test_wrap(void) {
    Com_Mat4 base, turned, identity;
    Com_Mat4Identity(&identity);
    static const float angles[] = {0.0f,         -0.0f,       3.14159265f,
                                   -3.14159265f, 1.57079633f, -1.57079633f};
    for (size_t a = 0; a < sizeof angles / sizeof angles[0]; ++a) {
        Com_Mat4RotateY(&base, angles[a]);
        for (int turns = -3; turns <= 3; ++turns) {
            Com_Mat4RotateY(&turned, angles[a] + (float)turns * 2.0f * PI);
            Test_Check(same_matrix(&base, &turned), "a whole turn changes nothing");
        }
    }
    Com_Mat4RotateY(&base, PI);
    Com_Mat4RotateY(&turned, -PI);
    Test_Check(same_matrix(&base, &turned), "plus and minus half a turn meet");
    Com_Mat4RotateY(&turned, FLT_TRUE_MIN);
    Test_Check(same_matrix(&turned, &identity), "a subnormal angle is no turn");
    Com_Mat4RotateY(&turned, FLT_MAX);
    const float cosine = turned.elements[0], sine = turned.elements[8];
    Test_Check(near_to(cosine * cosine + sine * sine, 1.0f),
               "the largest angle still gives a rotation");
    Com_Mat4RotateY(&turned, NAN);
    Test_Check(isnan(turned.elements[0]) && turned.elements[5] == 1.0f &&
                   turned.elements[15] == 1.0f,
               "a NaN angle poisons the turned axes only");

    const Com_Quat unit = {0.0f, 0.0f, 0.0f, 1.0f};
    const Com_Quat negated = {0.0f, 0.0f, 0.0f, -1.0f};
    Com_QuatMatrix(&base, unit);
    Com_QuatMatrix(&turned, negated);
    Test_Check(same_matrix(&base, &identity) && same_matrix(&turned, &identity),
               "a quaternion and its negation are one rotation");
    Com_QuatMatrix(&turned, (Com_Quat){0.0f, 0.0f, 0.0f, 0.0f});
    Test_Check(turned.elements[0] == 0.0f && turned.elements[5] == 0.0f &&
                   turned.elements[15] == 1.0f,
               "a zero quaternion flattens the axes");
}

static void test_multiply_and_point(void) {
    Com_Mat4 move, scale, out;
    Com_Mat4Identity(&move);
    move.elements[12] = -5.0f;
    scale = scaled(-2.0f, 3.0f, 0.0f);
    Com_Mat4Multiply(&out, &move, &scale);
    Test_Check(vec_near(Com_Mat4Point(&out, (Com_Vec3){1.0f, -1.0f, 9.0f}), -7.0f, -3.0f, 0.0f),
               "negative and zero scales apply before the move");
    Com_Mat4Multiply(&move, &move, &scale);
    Test_Check(same_matrix(&move, &out), "the output may be the left input");
    Com_Mat4Identity(&out);
    Com_Mat4Multiply(&scale, &out, &scale);
    Test_Check(scale.elements[0] == -2.0f && scale.elements[5] == 3.0f,
               "the output may be the right input");
    Com_Vec3 point = Com_Mat4Point(&out, (Com_Vec3){FLT_MAX, -FLT_MAX, FLT_TRUE_MIN});
    Test_Check(point.x == FLT_MAX && point.y == -FLT_MAX && point.z >= 0.0f,
               "identity keeps the extremes");
    point = Com_Mat4Point(&out, (Com_Vec3){INFINITY, 1.0f, 1.0f});
    Test_Check(isinf(point.x) && isnan(point.y), "zero times infinity is NaN, not zero");
}

static void test_inverse(void) {
    Com_Mat4 out = filled(7.0f), matrix = scaled(1.0f, 1.0f, 0.0f);
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix) && untouched(&out),
               "a flat matrix has no inverse");
    matrix = scaled(NAN, 1.0f, 1.0f);
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix) && untouched(&out), "a NaN matrix is refused");
    matrix = scaled(INFINITY, 1.0f, 1.0f);
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix) && untouched(&out),
               "an infinite matrix is refused");
    matrix = scaled(FLT_MAX, FLT_MAX, 1.0f);
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix) && untouched(&out),
               "an overflowing determinant is refused");
    matrix = scaled(1.0e-16f, 1.0e-16f, 1.0e-16f);
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix) && untouched(&out),
               "a determinant that underflows is refused");
    matrix = scaled(-2.0f, 4.0f, 0.5f);
    matrix.elements[13] = 8.0f;
    Test_Check(Com_Mat4InverseAffine(&out, &matrix), "a mirrored matrix inverts");
    Test_Check(vec_near(Com_Mat4Point(&out, Com_Mat4Point(&matrix, (Com_Vec3){3.0f, -4.0f, 5.0f})),
                        3.0f, -4.0f, 5.0f),
               "the inverse undoes the matrix");
    Test_Check(Com_Mat4InverseAffine(&matrix, &matrix) && same_matrix(&matrix, &out),
               "the output may be the input");
}

static void test_look_at(void) {
    const Com_Vec3 origin = {0.0f, 0.0f, 0.0f}, ahead = {0.0f, 0.0f, -1.0f},
                   up = {0.0f, 1.0f, 0.0f};
    Com_Mat4 out = filled(7.0f), identity;
    Test_Check(!Com_Mat4LookAt(&out, origin, origin, up), "an eye on its target is refused");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0.0f, -3.0f, 0.0f}, up),
               "a view along up is refused");
    Test_Check(!Com_Mat4LookAt(&out, origin, ahead, origin), "a zero up is refused");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){NAN, 0.0f, -1.0f}, up),
               "a NaN target is refused");
    Test_Check(!Com_Mat4LookAt(&out, (Com_Vec3){INFINITY, 0.0f, 0.0f}, ahead, up),
               "an infinite eye is refused");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0.0f, 0.0f, -FLT_MAX}, up),
               "a length that overflows is refused");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0.0f, 0.0f, -FLT_TRUE_MIN}, up),
               "a length that underflows is refused");
    Test_Check(untouched(&out), "a refusal leaves the output alone");
    Com_Mat4Identity(&identity);
    Test_Check(Com_Mat4LookAt(&out, origin, ahead, up) && same_matrix(&out, &identity),
               "the default camera is the identity");
}

static void test_perspective(void) {
    static const float refused[][4] = {
        {0.0f, 1.0f, 1.0f, 2.0f},      {-60.0f, 1.0f, 1.0f, 2.0f}, {180.0f, 1.0f, 1.0f, 2.0f},
        {NAN, 1.0f, 1.0f, 2.0f},       {60.0f, 0.0f, 1.0f, 2.0f},  {60.0f, -1.0f, 1.0f, 2.0f},
        {60.0f, INFINITY, 1.0f, 2.0f}, {60.0f, 1.0f, 0.0f, 2.0f},  {60.0f, 1.0f, -1.0f, 2.0f},
        {60.0f, 1.0f, 2.0f, 2.0f},     {60.0f, 1.0f, 3.0f, 2.0f},  {60.0f, 1.0f, 1.0f, INFINITY},
        {60.0f, 1.0f, NAN, 2.0f},      {60.0f, NAN, 1.0f, 2.0f},   {60.0f, 1.0f, 1.0f, NAN},
    };
    Com_Mat4 out = filled(7.0f);
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!Com_Mat4Perspective(&out, refused[i][0], refused[i][1], refused[i][2],
                                        refused[i][3]) &&
                       untouched(&out),
                   "a lens outside its range is refused and writes nothing");
    Test_Check(Com_Mat4Perspective(&out, 90.0f, 1.0f, 1.0f, FLT_MAX) &&
                   near_to(out.elements[0], 1.0f) && near_to(out.elements[10], -1.0f) &&
                   near_to(out.elements[14], -1.0f),
               "the farthest plane stays finite");
    Test_Check(Com_Mat4Perspective(&out, nextafterf(180.0f, 0.0f), 1.0f, 1.0f, 2.0f) &&
                   isfinite(out.elements[5]) && fabsf(out.elements[5]) < 0.001f,
               "a lens just under half a turn is nearly flat");
}

static void test_planes(void) {
    const Com_Vec3 a = {0.0f, 0.0f, 2.0f}, b = {1.0f, 0.0f, 2.0f}, c = {0.0f, 1.0f, 2.0f};
    Com_Plane plane;
    Test_Check(Com_PlaneFromPoints(&plane, a, b, c) && vec_near(plane.normal, 0.0f, 0.0f, -1.0f) &&
                   near_to(plane.distance, -2.0f),
               "the winding fixes the side of the normal");
    Test_Check(Com_PlaneFromPoints(&plane, a, c, b) && vec_near(plane.normal, 0.0f, 0.0f, 1.0f) &&
                   near_to(plane.distance, 2.0f),
               "the other winding flips it");
    const Com_Plane before = plane;
    Test_Check(!Com_PlaneFromPoints(&plane, a, a, c) && !Com_PlaneFromPoints(&plane, a, b, b) &&
                   !Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){-4.0f, 0.0f, 2.0f}),
               "repeated and collinear points make no plane");
    Test_Check(!Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){0.0f, NAN, 0.0f}) &&
                   !Com_PlaneFromPoints(&plane, a, b, (Com_Vec3){0.0f, INFINITY, 0.0f}) &&
                   !Com_PlaneFromPoints(&plane, a, (Com_Vec3){FLT_MAX, 0.0f, 2.0f}, c),
               "a point that is not finite or overflows makes no plane");
    Test_Check(plane.distance == before.distance && plane.normal.z == before.normal.z,
               "a refusal leaves the plane alone");
}

static void test_bounds(void) {
    Com_Bounds out = {{7.0f, 7.0f, 7.0f}, {7.0f, 7.0f, 7.0f}};
    Com_PointBounds(&out, nullptr, 0);
    Test_Check(vec_near(out.min, 0.0f, 0.0f, 0.0f) && vec_near(out.max, 0.0f, 0.0f, 0.0f),
               "no points, empty box");
    const Com_Vec3 points[] = {
        {NAN, -FLT_MAX, FLT_TRUE_MIN}, {-3.0f, FLT_MAX, -0.0f}, {4.0f, NAN, -2.0f}};
    Com_PointBounds(&out, points, 3);
    Test_Check(out.min.x == -3.0f && out.max.x == 4.0f && out.min.y == -FLT_MAX &&
                   out.max.y == FLT_MAX && out.min.z == -2.0f && out.max.z >= 0.0f,
               "a NaN never widens or hides an axis");
    const Com_Mat4 mirror = scaled(-2.0f, 0.0f, 1.0f);
    const Com_Bounds box = {{-1.0f, -1.0f, -1.0f}, {3.0f, 5.0f, 1.0f}};
    Com_Mat4Bounds(&out, &mirror, &box);
    Test_Check(vec_near(out.min, -6.0f, 0.0f, -1.0f) && vec_near(out.max, 2.0f, 0.0f, 1.0f),
               "a mirrored or flat transform keeps min under max");
    Com_Bounds in_place = box;
    Com_Mat4Bounds(&in_place, &mirror, &in_place);
    Test_Check(vec_near(in_place.min, -6.0f, 0.0f, -1.0f) &&
                   vec_near(in_place.max, 2.0f, 0.0f, 1.0f),
               "the output may be the input");
}

int main(void) {
    test_acos();
    test_wrap();
    test_multiply_and_point();
    test_inverse();
    test_look_at();
    test_perspective();
    test_planes();
    test_bounds();
    return 0;
}
