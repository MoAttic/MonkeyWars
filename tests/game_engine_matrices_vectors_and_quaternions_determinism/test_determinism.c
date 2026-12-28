/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Every result lands in freshly allocated memory filled with a poison byte. The same inputs
 * must give the same bytes whatever the poison was, different inputs must give different bytes, and
 * every float must be finite.
 */
#include "engine_math.h"

extern float g_frameElapsedTime;

typedef struct {
    uint64_t hash;
    unsigned char poison;
} Run;

static void Absorb(Run *run, const void *bytes, size_t size) {
    const unsigned char *p = bytes;
    for (size_t i = 0; i < size; ++i)
        run->hash = (run->hash ^ p[i]) * UINT64_C(1099511628211);
}

static void *Fresh(const Run *run, size_t size) {
    void *memory = malloc(size);
    Test_Check(memory != NULL, "allocation");
    memset(memory, run->poison, size);
    return memory;
}

/* Digests a float result the unit wrote in full, then releases it. */
static void Take(Run *run, void *result, size_t size) {
    Test_Check(Math_Finite(result, size / sizeof(float)), "finite output");
    Absorb(run, result, size);
    free(result);
}

#define OUT(type, name) type *name = Fresh(run, sizeof(type))
#define TAKE(name) Take(run, name, sizeof *(name))
#define SCALAR(expression)                                                                         \
    do {                                                                                           \
        const float scalar = (expression);                                                         \
        Test_Check(isfinite(scalar), "finite scalar");                                             \
        Absorb(run, &scalar, sizeof scalar);                                                       \
    } while (0)

static void Matrices(Run *run, float k) {
    Mat4 a, b;
    Graphu64_MatrixFromEulerXYZ(a.m, k, k * 0.5F, -k);
    TranslateMatrix((char *)a.m, k, 2 * k, 3 * k);
    Graphu64_BuildScaleMatrix(b.m, k + 1, k + 2, k + 3);
    TranslateMatrix((char *)b.m, -k, k, k);
    {
        OUT(Mat4, m);
        Graphu64_MultiplyAffineMatrices(m->m, a.m, b.m);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_MultiplyMatrices(m->m, a.m, b.m);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_InvertAffineMatrix(m->m, a.m);
        TAKE(m);
    }
    typedef void Build(void *, float);
    Build *const build[] = {BuildPitchMatrix, BuildYawMatrix, BuildRollMatrix};
    for (int i = 0; i < 3; ++i) {
        OUT(Mat4, m);
        build[i](m->m, k);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_BuildAxisAngleMatrix((float (*)[4])m->m, k, 0.6F, 0.0F, 0.8F);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_BuildTranslationMatrix(m->m, k, k, k);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_IdentityMatrix(m->m);
        TranslateMatrixLocal(m->m, k, k, k);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_CopyScaledMatrix(m->m, a.m, k, k, k);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_CopySwappedMatrixBasis(m->m, a.m);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_CopySwappedMatrixCoordinates(m->m, a.m);
        TAKE(m);
    }
    {
        OUT(PackedMatrix, packed);
        OUT(Mat4, m);
        Graphu64_ConvertMatrixToFixed(a.m, packed);
        Graphu64_ConvertMatrixToFloat(m->m, packed);
        Absorb(run, packed, sizeof *packed);
        free(packed);
        TAKE(m);
    }
    {
        OUT(PackedMatrix, packed);
        OUT(Mat4, m);
        GraphU64_PackFixedMatrix(a.m, packed);
        Graphu64_UnpackFixedMatrix(m->m, packed);
        Absorb(run, packed, sizeof *packed);
        free(packed);
        TAKE(m);
    }
}

static void Views(Run *run, float k) {
    Vec3 eye = {k, 2 * k, 3 * k}, target = {-k, 1, 5}, up = {0, 1, 0};
    {
        OUT(Mat4, m);
        Graphu64_BuildLookAtMatrix((float (*)[4])m->m, eye.x, eye.y, eye.z, target.x, target.y,
                                   target.z, 0, 1, 0);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Graphu64_ComputeViewMatrix(m->m, &eye, &target, &up);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Vec3 direction = {k, 1, -k};
        BuildDirectionMatrix(m->m, &direction);
        TAKE(m);
    }
    {
        OUT(Mat4, m);
        Vec3 direction = {k, -1, k};
        Graphu64_BuildPlaneProjectionMatrix(m->m, &direction, k);
        TAKE(m);
    }
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const float aspect = (float)test_matrix_sizes[i].width / (float)test_matrix_sizes[i].height;
        OUT(Mat4, m);
        Camera_Perspective(m->m, NULL, 40.0F + k, aspect, 4.0F, 4000.0F, 1.0F);
        TAKE(m);
        float (*planes)[6][4] = Fresh(run, sizeof *planes);
        Vec3 c0 = {-aspect, 1, k + 1}, c1 = {aspect, 1, k + 1};
        Vec3 c2 = {-aspect, -1, k + 1}, c3 = {aspect, -1, k + 1};
        Visdata_BuildFrustumPlanes(*planes, &eye, &c0, &c1, &c2, &c3);
        TAKE(planes);
    }
}

static void Vectors(Run *run, float k) {
    Vec3 a = {k, -2 * k, 3}, b = {4, k, -k}, n = {0.6F, 0.0F, 0.8F};
    {
        OUT(Vec3, v);
        Graphu64_CrossVectors(v, &a, &b);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_AddVec3(v, &a, &b);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_SubtractVectors(v, &a, &b);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_MultiplyVectorComponents(v, &a, &b);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_InterpolateVector(v, k, &a, &b);
        Graphu64_NormalizeVec3(&v->x);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_ReflectVector(v, &a, &n, k);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        *v = Graphu64_ProjectVectorPreservingLength(&a, &n);
        TAKE(v);
    }
    {
        OUT(Vec3, v);
        Graphu64_ProjectOntoCrossNormal(v, &a, &b, &n);
        TAKE(v);
    }
    {
        OUT(Edge, edge);
        Graphu64_InitializeEdge(edge, &a, &b);
        Graphu64_NormalizeEdgeDirection(edge);
        TAKE(edge);
    }
    SCALAR(Graphu64_GetHorizontalAngle(&a));
    SCALAR(Graphu64_GetVerticalAngle(&a.x));
    SCALAR(Graphu64_GetPointDistance(&a.x, &b.x));
}

static void AnglesAndQuaternions(Run *run, float k) {
    SCALAR(Graphu64_GetAngleDistance(k, -k));
    SCALAR(Graphu64_GetWrappedDifference(3 * k, k));
    SCALAR(Graphu64_GetNegatedWrappedDifference(k, 5 * k));
    SCALAR(Graphu64_InterpolateWrappedValue(0.3F, k, -2 * k));
    SCALAR(Graphu64_NegateWrappedValue(9 * k));
    SCALAR(Graphu64_ArcCos(k / 10.0F));

    Quat from = Quat_AxisAngle((Vec3){1, 2, 3}, k), to = Quat_AxisAngle((Vec3){-1, 1, k}, 2 * k);
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        g_frameElapsedTime = (float)TestMatrix_FrameSeconds(&test_matrix_rates[i]);
        SCALAR(Graphu64_DecayToZero(k, 3.0F, g_frameElapsedTime));
        SCALAR(Graphu64_ApproachValue(k, -k, 3.0F, g_frameElapsedTime));
        SCALAR(Graphu64_IntegrateBoundedValue(k, -3.0F, 8.0F, g_frameElapsedTime));
        OUT(Quat, q);
        *q = from;
        g_frameElapsedTime *= 60.0F;
        Graphu64_ApproachQuaternion(q, &to, g_frameElapsedTime);
        TAKE(q);
    }
    {
        OUT(Quat, q);
        MultiplyQuaternions(q, &from, &to);
        TAKE(q);
    }
    {
        OUT(Mat4, m);
        MatrixFromQuaternion(&from.x, m->m);
        TAKE(m);
    }
    {
        OUT(Quat, q);
        Graphu64_InterpolateQuaternionArc(q, 0.3F, &from, &to);
        TAKE(q);
    }
    {
        OUT(Quat, q);
        Graphu64_InterpolateQuaternionWithLinearFallback(q, 0.3F, &from, &to);
        TAKE(q);
    }
    {
        OUT(Quat, q);
        Vec3 direction = {k, 1, -k};
        *q = Graphu64_BuildDirectionQuaternion(&direction);
        TAKE(q);
    }
}

typedef void Group(Run *run, float k);

static uint64_t Digest(Group *group, unsigned char poison, float k) {
    Run run = {UINT64_C(14695981039346656037), poison};
    group(&run, k);
    return run.hash;
}

int main(void) {
    Group *const groups[] = {Matrices, Views, Vectors, AnglesAndQuaternions};
    const float inputs[] = {0.25F, 0.5F, 1.75F, 3.0F};
    for (size_t g = 0; g < sizeof groups / sizeof *groups; ++g) {
        uint64_t seen[sizeof inputs / sizeof *inputs];
        for (size_t i = 0; i < sizeof inputs / sizeof *inputs; ++i) {
            seen[i] = Digest(groups[g], 0xA5, inputs[i]);
            Test_Check(seen[i] == Digest(groups[g], 0x5A, inputs[i]),
                       "poisoned runs give identical bytes");
            for (size_t j = 0; j < i; ++j)
                Test_Check(seen[i] != seen[j], "distinct inputs give distinct digests");
            printf("digest group %zu input %g: %016llx\n", g, (double)inputs[i],
                   (unsigned long long)seen[i]);
        }
    }
    return 0;
}
