/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Matrix, view, projection and frustum math of the engine. */
#include "engine_math.h"

#include <float.h>

/* An invertible, non-uniformly scaled, rotated and translated affine transform. */
static Mat4 Transform(float yaw, float pitch, float scale) {
    Mat4 out;
    Graphu64_MatrixFromEulerXYZ(out.m, pitch, yaw, 0.3F);
    ScaleMatrixLocal(out.m, scale, scale * 2.0F, scale * 0.5F);
    TranslateMatrix((char *)out.m, 12.5F, -7.0F, 33.0F);
    return out;
}

static void CheckProducts(void) {
    Mat4 a = Transform(0.7F, -0.4F, 1.5F);
    Mat4 b = Transform(-2.1F, 1.1F, 0.75F);
    Mat4 identity, out, full, inverse, copy;

    Graphu64_IdentityMatrix(identity.m);
    Graphu64_MultiplyAffineMatrices(out.m, a.m, identity.m);
    Math_CheckArray(out.m, a.m, 16, 0.0F, "affine multiply by identity");
    CopyMatrix(copy.m, a.m);
    Math_CheckArray(copy.m, a.m, 16, 0.0F, "copy matrix");

    Graphu64_MultiplyAffineMatrices(out.m, a.m, b.m);
    Graphu64_MultiplyMatrices(full.m, a.m, b.m);
    Math_CheckArray(out.m, full.m, 16, 1e-4F, "affine and full multiply agree");

    Vec3 point = {3.0F, -4.0F, 5.0F}, direct, first, second;
    Graphu64_TransformPoint(out.m, &point, &direct);
    Graphu64_TransformPoint(a.m, &point, &first);
    Graphu64_TransformPoint(b.m, &first, &second);
    Math_CheckArray(&direct.x, &second.x, 3, 1e-3F, "product applies left then right");

    float batch[3];
    Graphu64_TransformPoints(out.m, &point.x, batch, 1);
    Math_CheckArray(batch, &direct.x, 3, 0.0F, "point array matches single point");

    Graphu64_InvertAffineMatrix(inverse.m, a.m);
    Graphu64_MultiplyAffineMatrices(out.m, a.m, inverse.m);
    Math_CheckArray(out.m, identity.m, 16, 1e-4F, "matrix times inverse");

    Mat4 singular = a;
    ScaleMatrixLocal(singular.m, 0.0F, 1.0F, 1.0F);
    Graphu64_InvertAffineMatrix(inverse.m, singular.m);
    Math_CheckArray(inverse.m, singular.m, 16, 0.0F, "singular input is copied unchanged");

    Mat4 transposed = a, back = a;
    Graphu64_TransposeMatrixBasis(transposed.m, a.m);
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            Math_CheckNear(transposed.m[row * 4 + column], a.m[column * 4 + row], 0.0F,
                           "basis transpose");
    Graphu64_TransposeMatrixBasis(back.m, transposed.m);
    Math_CheckArray(back.m, a.m, 16, 0.0F, "transposing twice restores");

    Vec3 byRows, byTransposed;
    Graphu64_TransformDirectionTranspose(a.m, &point, &byRows);
    Graphu64_TransformDirection(transposed.m, &point, &byTransposed);
    Math_CheckArray(&byRows.x, &byTransposed.x, 3, 0.0F, "transpose direction transform");

    Mat4 swapped, twice;
    Graphu64_CopySwappedMatrixBasis(swapped.m, a.m);
    Graphu64_CopySwappedMatrixBasis(twice.m, swapped.m);
    Math_CheckArray(twice.m, a.m, 16, 0.0F, "row swap is its own inverse");
    Graphu64_CopySwappedMatrixCoordinates(swapped.m, a.m);
    Graphu64_CopySwappedMatrixCoordinates(twice.m, swapped.m);
    Math_CheckArray(twice.m, a.m, 16, 0.0F, "column swap is its own inverse");
}

static void CheckBuilders(void) {
    typedef void Build(void *, float);
    Build *const build[] = {BuildPitchMatrix, BuildYawMatrix, BuildRollMatrix};
    Build *const local[] = {PitchMatrixLocal, YawMatrixLocal, RollMatrixLocal};
    Build *const world[] = {PitchMatrix, YawMatrix, RollMatrix};
    const float angles[] = {0.0F, 0.5F, -2.5F, PI_F, 100.0F};

    for (int axis = 0; axis < 3; ++axis)
        for (size_t i = 0; i < sizeof angles / sizeof *angles; ++i) {
            const float angle = angles[i];
            Mat4 rotation, other, base = Transform(0.4F, 0.9F, 1.25F), expected, actual;
            float rows[4][4];
            build[axis](rotation.m, angle);
            const Vec3 about = {(float)(axis == 0), (float)(axis == 1), (float)(axis == 2)};
            Graphu64_BuildAxisAngleMatrix(rows, angle, about.x, about.y, about.z);
            Math_CheckArray(rotation.m, &rows[0][0], 16, 1e-6F, "axis builder matches axis angle");
            Quat q = Quat_AxisAngle(about, angle);
            MatrixFromQuaternion(&q.x, other.m);
            Math_CheckArray(rotation.m, other.m, 16, 1e-5F, "axis builder matches quaternion");

            actual = base;
            local[axis](actual.m, angle);
            Graphu64_MultiplyAffineMatrices(expected.m, rotation.m, base.m);
            Math_CheckArray(actual.m, expected.m, 16, 1e-4F, "local rotation premultiplies");
            actual = base;
            world[axis](actual.m, angle);
            Graphu64_MultiplyAffineMatrices(expected.m, base.m, rotation.m);
            Math_CheckArray(actual.m, expected.m, 16, 1e-4F, "world rotation postmultiplies");
        }

    Mat4 x, y, z, xy, xyz, euler;
    BuildPitchMatrix(x.m, 0.3F);
    BuildYawMatrix(y.m, -1.2F);
    BuildRollMatrix(z.m, 2.6F);
    Graphu64_MultiplyAffineMatrices(xy.m, x.m, y.m);
    Graphu64_MultiplyAffineMatrices(xyz.m, xy.m, z.m);
    Graphu64_MatrixFromEulerXYZ(euler.m, 0.3F, -1.2F, 2.6F);
    Math_CheckArray(euler.m, xyz.m, 16, 1e-6F, "euler equals X then Y then Z");

    Mat4 m, n;
    float values[3];
    Graphu64_BuildTranslationMatrix(m.m, 1.0F, 2.0F, 3.0F);
    Graphu64_GetMatrixTranslation((char *)m.m, values);
    Math_CheckArray(values, (const float[]){1.0F, 2.0F, 3.0F}, 3, 0.0F, "translation read back");
    TranslateMatrixLocal(m.m, 1.0F, 1.0F, 1.0F);
    Graphu64_GetMatrixTranslation((char *)m.m, values);
    Math_CheckArray(values, (const float[]){2.0F, 3.0F, 4.0F}, 3, 0.0F, "local translation");

    Graphu64_BuildScaleMatrix(m.m, 2.0F, 3.0F, 4.0F);
    Graphu64_GetMatrixScale(m.m, values);
    Math_CheckArray(values, (const float[]){2.0F, 3.0F, 4.0F}, 3, 0.0F, "scale read back");
    Graphu64_CopyScaledMatrix(n.m, m.m, 0.5F, 2.0F, 0.25F);
    Graphu64_GetMatrixScale(n.m, values);
    Math_CheckArray(values, (const float[]){1.0F, 6.0F, 1.0F}, 3, 0.0F, "scaled copy");
    Graphu64_ScaleMatrixWorld(n.m, 3.0F, 1.0F, 1.0F);
    Math_CheckNear(n.m[0], 3.0F, 0.0F, "world scale of the x column");
}

static void CheckFixedPoint(void) {
    Mat4 source, out;
    PackedMatrix packed, affine;
    for (int i = 0; i < 16; ++i)
        source.m[i] = (float)(i - 8) * 1.25F;
    GraphU64_PackFixedMatrix(source.m, &packed);
    Graphu64_UnpackFixedMatrix(out.m, &packed);
    Math_CheckArray(out.m, source.m, 16, 0.0F, "fixed round trip");

    source.m[3] = source.m[7] = source.m[11] = 0.0F;
    source.m[15] = 1.0F;
    Graphu64_ConvertMatrixToFixed(source.m, &affine);
    Graphu64_ConvertMatrixToFloat(out.m, &affine);
    Math_CheckArray(out.m, source.m, 16, 0.0F, "affine fixed round trip");

    for (unsigned i = 0; i < 16; ++i)
        source.m[i] = (i & 1U) ? FLT_MAX : -FLT_MAX;
    GraphU64_PackFixedMatrix(source.m, &packed);
    Graphu64_UnpackFixedMatrix(out.m, &packed);
    for (unsigned i = 0; i < 16; ++i)
        Math_CheckNear(out.m[i], (i & 1U) ? 32768.0F : -32768.0F, 0.01F, "fixed saturation");

    Graphu64_ClampMatrixToFixedRange(source.m);
    for (unsigned i = 0; i < 16; ++i)
        Math_CheckNear(source.m[i], (i & 1U) ? 32767.0F : -32767.0F, 0.0F, "range clamp");
}

static void CheckOrthonormal(const Mat4 *m, const char *what) {
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b) {
            float dot = 0.0F;
            for (int i = 0; i < 3; ++i)
                dot += m->m[a * 4 + i] * m->m[b * 4 + i];
            Math_CheckNear(dot, a == b ? 1.0F : 0.0F, 1e-5F, what);
        }
}

/* A view matrix must be orthonormal and carry the eye to the origin and the target down -Z. */
static void CheckView(const Mat4 *view, Vec3 eye, Vec3 target) {
    CheckOrthonormal(view, "view basis");
    Vec3 delta, atEye, atTarget;
    Graphu64_SubtractVectors(&delta, &target, &eye);
    const float distance = Vec3_Length(delta);
    const float tolerance = 1e-5F * (1.0F + Vec3_Length(eye) + distance);
    Graphu64_TransformPoint((void *)view->m, &eye, &atEye);
    Graphu64_TransformPoint((void *)view->m, &target, &atTarget);
    Math_CheckArray(&atEye.x, (const float[]){0.0F, 0.0F, 0.0F}, 3, tolerance, "eye at origin");
    Math_CheckArray(&atTarget.x, (const float[]){0.0F, 0.0F, -distance}, 3, tolerance,
                    "target ahead");
}

static void CheckViews(void) {
    const Vec3 eyes[] = {{0, 0, 0}, {10, 20, -30}, {-1000, 1, 1000}};
    const Vec3 targets[] = {{0, 0, -1}, {-5, 2, 8}, {-999, 1.5F, 999}};
    Vec3 up = {0, 1, 0};
    for (int i = 0; i < 3; ++i) {
        Vec3 eye = eyes[i], target = targets[i];
        Mat4 game, computed, lens;
        float rows[4][4];
        Graphu64_BuildLookAtMatrix(rows, eye.x, eye.y, eye.z, target.x, target.y, target.z, up.x,
                                   up.y, up.z);
        memcpy(game.m, rows, sizeof game.m);
        Graphu64_ComputeViewMatrix(computed.m, &eye, &target, &up);
        Camera_LookAt(lens.m, eye.x, eye.y, eye.z, target.x, target.y, target.z, up.x, up.y, up.z);
        CheckView(&game, eye, target);
        Math_CheckArray(computed.m, game.m, 16, 2e-3F, "both engine look-ats agree");
        Math_CheckArray(lens.m, game.m, 16, 2e-3F, "camera look-at agrees");
    }

    /* Degenerate inputs that must stay finite. */
    Vec3 eye = {4, 5, 6}, above = {4, 15, 6}, forwardUp = {0, 1, 0};
    Mat4 view;
    Graphu64_ComputeViewMatrix(view.m, &eye, &eye, &forwardUp);
    Test_Check(Math_Finite(view.m, 16), "coincident eye and target, up off axis");
    Graphu64_ComputeViewMatrix(view.m, &eye, &above, &forwardUp);
    Test_Check(Math_Finite(view.m, 16), "vertical view, parallel up");
    CheckOrthonormal(&view, "vertical view basis");
    float rows[4][4];
    Graphu64_BuildLookAtMatrix(rows, 4, 5, 6, 4, 15, 6, 0, 1, 0);
    Test_Check(Math_Finite(&rows[0][0], 16), "look-at with parallel up");
}

/* Degenerate inputs that yield non-finite output today. Reported, not asserted. */
static void ReportViewFindings(void) {
    Vec3 eye = {4, 5, 6}, right = {14, 5, 6}, up = {1, 0, 0};
    float rows[4][4];
    Mat4 m;
    Graphu64_BuildLookAtMatrix(rows, 4, 5, 6, 4, 5, 6, 0, 1, 0);
    printf("observed: BuildLookAtMatrix eye==target finite=%d\n", Math_Finite(&rows[0][0], 16));
    Graphu64_BuildLookAtMatrix(rows, 4, 5, 6, 14, 5, 6, 1, 0, 0);
    printf("observed: BuildLookAtMatrix view and up both X finite=%d\n",
           Math_Finite(&rows[0][0], 16));
    Graphu64_ComputeViewMatrix(m.m, &eye, &right, &up);
    printf("observed: ComputeViewMatrix view and up both X finite=%d\n", Math_Finite(m.m, 16));
    Graphu64_ComputeViewMatrix(m.m, &eye, &eye, &up);
    printf("observed: ComputeViewMatrix eye==target, up X finite=%d\n", Math_Finite(m.m, 16));
    Camera_LookAt(m.m, 4, 5, 6, 4, 5, 6, 0, 1, 0);
    printf("observed: Camera_LookAt eye==target finite=%d\n", Math_Finite(m.m, 16));
    Camera_LookAt(m.m, 4, 5, 6, 4, 15, 6, 0, 1, 0);
    printf("observed: Camera_LookAt parallel up finite=%d\n", Math_Finite(m.m, 16));
    Vec3 flat = {1, 0, 0};
    Graphu64_BuildPlaneProjectionMatrix(m.m, &flat, 0.0F);
    printf("observed: BuildPlaneProjectionMatrix direction.y==0 finite=%d\n", Math_Finite(m.m, 16));
}

/* Projection and frustum at every matrix surface size. */
static int CheckSize(const TestMatrixSize *size, void *user) {
    (void)user;
    const float aspect = (float)size->width / (float)size->height;
    const float nearZ = 10.0F, farZ = 4000.0F, fovy = 60.0F;
    const float half = tanf(fovy * PI_F / 360.0F);
    Mat4 projection;
    uint16_t norm = 0;
    Camera_Perspective(projection.m, &norm, fovy, aspect, nearZ, farZ, 1.0F);
    Test_Check(Math_Finite(projection.m, 16) && norm != 0, size->label);

    const float depths[] = {nearZ, farZ};
    for (int d = 0; d < 2; ++d) {
        const float depth = depths[d];
        Vec3 corner = {depth * half * aspect, depth * half, -depth}, ndc;
        Graphu64_ProjectPoint(projection.m, &corner, &ndc);
        Math_CheckNear(ndc.x, 1.0F, 1e-4F, size->label);
        Math_CheckNear(ndc.y, 1.0F, 1e-4F, size->label);
        Math_CheckNear(ndc.z, d ? 1.0F : -1.0F, 1e-4F, size->label);
    }

    const float depth = 100.0F, x = depth * half * aspect, y = depth * half;
    Vec3 eye = {0, 0, 0};
    Vec3 topLeft = {-x, y, depth}, topRight = {x, y, depth};
    Vec3 bottomLeft = {-x, -y, depth}, bottomRight = {x, -y, depth};
    float planes[6][4];
    Visdata_BuildFrustumPlanes(planes, &eye, &topLeft, &topRight, &bottomLeft, &bottomRight);
    Test_Check(Math_Finite(&planes[0][0], 24), size->label);

    float inside[3] = {x * 0.45F, -y * 0.45F, depth * 0.5F};
    Test_Check(Visdata_ContainsPoint(planes, inside), size->label);
    float outside[5][3] = {{x, 0, depth * 0.5F},
                           {-x, 0, depth * 0.5F},
                           {0, y, depth * 0.5F},
                           {0, 0, depth * 1.5F},
                           {0, 0, -depth}};
    for (int i = 0; i < 5; ++i) {
        Test_Check(!Visdata_ContainsPoint(planes, outside[i]), size->label);
        float box[6] = {outside[i][0] - 0.01F, outside[i][1] - 0.01F, outside[i][2] - 0.01F,
                        outside[i][0] + 0.01F, outside[i][1] + 0.01F, outside[i][2] + 0.01F};
        Test_Check(!Visdata_TestBoxAgainstFrustum(planes, box), size->label);
    }
    float box[6] = {-1, -1, 40, 1, 1, 60};
    Test_Check(Visdata_TestBoxAgainstFrustum(planes, box), size->label);
    return 0;
}

static void CheckPlanes(void) {
    float plane[4] = {0, 1, 0, 2}, start[3] = {0, 0, 0}, end[3] = {0, 8, 0};
    Math_CheckNear(Visdata_GetPlaneSegmentFraction(plane, start, end), 0.25F, 0.0F,
                   "segment fraction");
    Test_Check(isfinite(Visdata_GetPlaneSegmentFraction(plane, start, start)), "parallel segment");
    Math_CheckNear(Visdata_EvaluatePlaneAtPoint(plane, end), 6.0F, 0.0F, "signed distance");

    Vec3 direction = {0.5F, -1.0F, 0.25F}, point = {3, 9, -2}, shadow;
    Mat4 projection;
    Graphu64_BuildPlaneProjectionMatrix(projection.m, &direction, 1.0F);
    Graphu64_TransformPoint(projection.m, &point, &shadow);
    Math_CheckArray(&shadow.x, (const float[]){7.0F, 1.0F, 0.0F}, 3, 1e-6F, "planar shadow");

    const Vec3 directions[] = {{0.6F, 0, 0.8F}, {0.48F, 0.6F, -0.64F}, {0, 1, 0}, {0, -1, 0}};
    for (int i = 0; i < 4; ++i) {
        Vec3 aim = directions[i];
        Mat4 m;
        BuildDirectionMatrix(m.m, &aim);
        CheckOrthonormal(&m, "direction matrix basis");
        Math_CheckArray(&m.m[8], &aim.x, 3, 1e-6F, "direction matrix forward row");
    }
    Vec3 none = {0, 0, 0};
    Mat4 m;
    BuildDirectionMatrix(m.m, &none);
    Test_Check(Math_Finite(m.m, 16), "zero direction matrix");
}

int main(void) {
    CheckProducts();
    CheckBuilders();
    CheckFixedPoint();
    CheckViews();
    CheckPlanes();
    Test_Check(TestMatrix_EachSize(CheckSize, NULL) == 0, "size sweep");
    ReportViewFindings();
    return 0;
}
