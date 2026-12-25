/* SPDX-License-Identifier: GPL-3.0-or-later */
/* com_math.c: known answers, refused degenerate inputs and a digest of one second of motion at each
 * tick rate. */
#include <float.h>
#include <math.h>

#include "qcommon/com_math.h"
#include "suite.h"

static const float pi = 3.1415927410125732f;

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 1.0e-4f * fmaxf(1.0f, fabsf(b));
}

static bool near_point(Com_Vec3 a, Com_Vec3 b) {
    return near_to(a.x, b.x) && near_to(a.y, b.y) && near_to(a.z, b.z);
}

static void known_answers(void) {
    Com_Mat4 identity;
    Suite_Fill(&identity, sizeof identity);
    Com_Mat4Identity(&identity);
    for (int i = 0; i < 16; ++i)
        Test_Check(identity.elements[i] == (i % 5 == 0 ? 1.0f : 0.0f), "the identity matrix");

    Com_Mat4 move = identity;
    move.elements[12] = 3;
    move.elements[13] = -4;
    move.elements[14] = 5;
    Com_Mat4 turn;
    Suite_Fill(&turn, sizeof turn);
    Com_Mat4RotateY(&turn, pi / 2);
    Com_Mat4 both, aliased = move;
    Suite_Fill(&both, sizeof both);
    Com_Mat4Multiply(&both, &move, &turn);
    Com_Mat4Multiply(&aliased, &aliased, &turn);
    for (int e = 0; e < 16; ++e)
        Test_Check(both.elements[e] == aliased.elements[e],
                   "a product may be written over a factor");
    Test_Check(near_point(Com_Mat4Point(&both, (Com_Vec3){1, 0, 0}), (Com_Vec3){3, -4, 4}),
               "the right factor applies first");

    Com_Mat4 inverse;
    Suite_Fill(&inverse, sizeof inverse);
    Test_Check(Com_Mat4InverseAffine(&inverse, &both), "a rigid motion has an inverse");
    Test_Check(near_point(Com_Mat4Point(&inverse, (Com_Vec3){3, -4, 4}), (Com_Vec3){1, 0, 0}),
               "the inverse undoes the motion");

    const Com_Quat i = {1, 0, 0, 0}, j = {0, 1, 0, 0};
    const Com_Quat k = Com_QuatMultiply(i, j);
    Test_Check(k.x == 0 && k.y == 0 && k.z == 1 && k.w == 0, "i times j is k");

    Test_Check(Com_Acos(1.0f) == 0 && near_to(Com_Acos(0.0f), pi / 2) && Com_Acos(-1.0f) == pi,
               "the ends and the middle of the arc cosine");
    Test_Check(Com_Acos(FLT_MAX) == 0 && Com_Acos(-FLT_MAX) == pi && Com_Acos(1.5f) == 0,
               "a cosine past one clamps to the end");
    Test_Check(near_to(Com_Acos(-0.0f), pi / 2) && isnan(Com_Acos(NAN)) &&
                   isnan(Com_Acos(INFINITY)),
               "minus zero is zero and a value that is no number stays none");

    Com_Bounds bounds;
    Suite_Fill(&bounds, sizeof bounds);
    Com_PointBounds(&bounds, NULL, 0);
    Test_Check(bounds.min.x == 0 && bounds.max.z == 0, "no points give empty bounds");

    const Com_Bounds box = {{-1, -2, -3}, {4, 5, 6}};
    Com_Vec3 corners[8];
    for (unsigned c = 0; c < 8; ++c)
        corners[c] = Com_Mat4Point(&both, (Com_Vec3){c & 1U ? box.max.x : box.min.x,
                                                     c & 2U ? box.max.y : box.min.y,
                                                     c & 4U ? box.max.z : box.min.z});
    Com_Bounds fitted, moved;
    Suite_Fill(&fitted, sizeof fitted);
    Suite_Fill(&moved, sizeof moved);
    Com_PointBounds(&fitted, corners, 8);
    Com_Mat4Bounds(&moved, &both, &box);
    Test_Check(near_point(fitted.min, moved.min) && near_point(fitted.max, moved.max),
               "moved bounds hold the moved corners");
}

static void refusals(void) {
    Com_Mat4 out;
    Suite_Fill(&out, sizeof out);
    const Com_Mat4 flat = {0};
    Com_Mat4 huge = {0};
    huge.elements[0] = huge.elements[5] = huge.elements[10] = FLT_MAX;
    Test_Check(!Com_Mat4InverseAffine(&out, &flat) && !Com_Mat4InverseAffine(&out, &huge),
               "a matrix with no finite determinant has no inverse");

    const Com_Vec3 origin = {0, 0, 0}, ahead = {0, 0, -1}, up = {0, 1, 0};
    Test_Check(!Com_Mat4LookAt(&out, origin, origin, up), "an eye on its target looks nowhere");
    Test_Check(!Com_Mat4LookAt(&out, origin, up, up), "an up along the view has no right");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0, 0, -1.0e-30f}, up),
               "a target too near to have a direction");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0, 0, -1.0e20f}, up),
               "a target too far to measure");
    Test_Check(!Com_Mat4LookAt(&out, origin, (Com_Vec3){NAN, 0, 0}, up), "no number is no target");

    static const float bad[][4] = {
        {0, 1, 1, 2},    {180, 1, 1, 2},  {-1, 1, 1, 2},   {90, 0, 1, 2},        {90, -1, 1, 2},
        {90, 1, 0, 2},   {90, 1, -1, 2},  {90, 1, 2, 2},   {90, 1, 3, 2},        {NAN, 1, 1, 2},
        {90, NAN, 1, 2}, {90, 1, NAN, 2}, {90, 1, 1, NAN}, {90, 1, 1, INFINITY},
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!Com_Mat4Perspective(&out, bad[i][0], bad[i][1], bad[i][2], bad[i][3]),
                   "a lens outside its range is refused");
    Test_Check(Suite_Untouched(&out, sizeof out), "a refused matrix is not written");

    Com_Plane plane;
    Suite_Fill(&plane, sizeof plane);
    Test_Check(!Com_PlaneFromPoints(&plane, origin, ahead, (Com_Vec3){0, 0, -2}) &&
                   !Com_PlaneFromPoints(&plane, origin, origin, origin) &&
                   Suite_Untouched(&plane, sizeof plane),
               "points on one line give no plane");
}

/* One second of a turning body and camera at a tick rate. */
static void motion(Digest *digest, int hertz) {
    const float step = 1.0f / (float)hertz;
    Com_Mat4 world;
    Suite_Fill(&world, sizeof world);
    Com_Mat4Identity(&world);
    for (int tick = 0; tick <= hertz; ++tick) {
        const float time = (float)tick * step;
        const float half = time * pi;
        const Com_Quat spin = Com_QuatMultiply((Com_Quat){0, sinf(half), 0, cosf(half)},
                                               (Com_Quat){sinf(half / 3), 0, 0, cosf(half / 3)});
        Com_Mat4 turned, yawed, inverse, view, lens;
        Suite_Fill(&turned, sizeof turned);
        Suite_Fill(&yawed, sizeof yawed);
        Suite_Fill(&inverse, sizeof inverse);
        Suite_Fill(&view, sizeof view);
        Suite_Fill(&lens, sizeof lens);
        Com_QuatMatrix(&turned, spin);
        turned.elements[12] = 1.0e6f * time;
        turned.elements[13] = 1.0e-6f * time;
        turned.elements[14] = -time;
        Com_Mat4RotateY(&yawed, 2 * half);
        Com_Mat4Multiply(&world, &turned, &yawed);
        Test_Check(Com_Mat4InverseAffine(&inverse, &world), "a turning body stays invertible");
        const Com_Vec3 eye = {cosf(2 * half) * 10, 3, sinf(2 * half) * 10};
        Test_Check(Com_Mat4LookAt(&view, eye, (Com_Vec3){0, 0, 0}, (Com_Vec3){0, 1, 0}),
                   "a circling camera sees the centre");
        Test_Check(Com_Mat4Perspective(&lens, 1.0f + 178.0f * time, 0.25f + time * 4, 0.1f, 1.0e5f),
                   "a lens inside its range");
        Com_Plane plane;
        Suite_Fill(&plane, sizeof plane);
        Test_Check(Com_PlaneFromPoints(&plane, eye, (Com_Vec3){1, 0, 0}, (Com_Vec3){0, 0, 1}),
                   "three points off one line give a plane");
        Com_Bounds bounds;
        Suite_Fill(&bounds, sizeof bounds);
        Com_Mat4Bounds(&bounds, &world, &(Com_Bounds){{-1, -1, -1}, {1, 1, 1}});
        const Com_Vec3 point = Com_Mat4Point(&inverse, eye);

        Digest_Bytes(digest, &world, sizeof world);
        Digest_Bytes(digest, &inverse, sizeof inverse);
        Digest_Bytes(digest, &view, sizeof view);
        Digest_Bytes(digest, &lens, sizeof lens);
        Digest_Bytes(digest, &spin, sizeof spin);
        Digest_Bytes(digest, &plane, sizeof plane);
        Digest_Bytes(digest, &bounds, sizeof bounds);
        Digest_Bytes(digest, &point, sizeof point);
        Digest_Float(digest, Com_Acos(2 * time - 1));
    }
}

uint64_t Scenario_Math(int variant) {
    static const int hertz[MATH_VARIANTS] = {37, 60, 144, 984};
    known_answers();
    refusals();
    Digest digest = Digest_Start();
    motion(&digest, hertz[variant]);
    return digest.value;
}
