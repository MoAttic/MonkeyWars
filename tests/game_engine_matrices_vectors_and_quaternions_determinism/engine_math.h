/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The layouts and prototypes of the engine math units under test, in plain C types, and the
 * checks the suites share. The game headers are older C than these tests, so the tests restate the
 * layouts and do not include them.
 */
#ifndef ENGINE_MATH_UNDER_TEST_H
#define ENGINE_MATH_UNDER_TEST_H

#include "test_check.h"
#include "test_matrix.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define PI_F 3.14159265F
#define TAU_F 6.28318531F

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    float x, y, z, w;
} Quat;

/** Row-vector 4x4: rows 0 to 2 are the basis, row 3 is the translation. */
typedef struct {
    float m[16];
} Mat4;

typedef struct {
    uint32_t upper[8];
    uint32_t lower[8];
} PackedMatrix;

typedef struct {
    float min[3];
    float max[3];
} Bounds;

/** A segment with its direction, unit direction and horizontal normal. */
typedef struct {
    Vec3 start, end, direction, unit, normal;
} Edge;


/* Matrices. */
void CopyMatrix(float *destination, float *source);
void Graphu64_TransposeMatrixBasis(float *destination, float *source);
void Graphu64_BuildPlaneProjectionMatrix(void *projection, void *direction, float plane);
void BuildDirectionMatrix(void *matrix, Vec3 *direction);
void Graphu64_GetMatrixTranslation(char *matrix, float *out);
void Graphu64_GetMatrixScale(void *matrix, float *out);
void TranslateMatrixLocal(void *matrix, float x, float y, float z);
void TranslateMatrix(char *matrix, float x, float y, float z);
void ScaleMatrixLocal(void *matrix, float x, float y, float z);
void Graphu64_CopyScaledMatrix(float *destination, float *source, float x, float y, float z);
void Graphu64_ScaleMatrixWorld(void *matrix, float x, float y, float z);
void BuildPitchMatrix(void *matrix, float angle);
void BuildYawMatrix(void *matrix, float angle);
void BuildRollMatrix(void *matrix, float angle);
void PitchMatrixLocal(void *matrix, float angle);
void PitchMatrix(void *matrix, float angle);
void YawMatrixLocal(void *matrix, float angle);
void YawMatrix(void *matrix, float angle);
void RollMatrixLocal(void *matrix, float angle);
void RollMatrix(void *matrix, float angle);
void Graphu64_CopySwappedMatrixBasis(float *destination, float *source);
void Graphu64_CopySwappedMatrixCoordinates(float *destination, float *source);
void Graphu64_IdentityMatrix(void *matrix);
void Graphu64_ClampMatrixToFixedRange(float *matrix);
void Graphu64_BuildTranslationMatrix(void *matrix, float x, float y, float z);
void Graphu64_BuildScaleMatrix(void *matrix, float x, float y, float z);
void Graphu64_BuildAxisAngleMatrix(float (*matrix)[4], float angle, float x, float y, float z);
void Graphu64_MatrixFromEulerXYZ(float *matrix, float x, float y, float z);
void Graphu64_InvertAffineMatrix(float *out, float *matrix);
void Graphu64_MultiplyAffineMatrices(float *out, float *left, float *right);
void Graphu64_MultiplyMatrices(float *out, float *left, float *right);
void GraphU64_PackFixedMatrix(float *source, PackedMatrix *destination);
void Graphu64_ConvertMatrixToFixed(float *source, PackedMatrix *destination);
void Graphu64_UnpackFixedMatrix(float *destination, PackedMatrix *source);
void Graphu64_ConvertMatrixToFloat(float *destination, PackedMatrix *source);

/* Views, projection and frustum. */
void Graphu64_BuildLookAtMatrix(float out[4][4], float eyeX, float eyeY, float eyeZ, float atX,
                                float atY, float atZ, float upX, float upY, float upZ);
void Graphu64_ComputeViewMatrix(void *out, Vec3 *eye, Vec3 *target, Vec3 *up);
void Camera_LookAt(float out[16], float eyeX, float eyeY, float eyeZ, float atX, float atY,
                   float atZ, float upX, float upY, float upZ);
void Camera_Perspective(float out[16], uint16_t *norm, float fovy, float aspect, float nearZ,
                        float farZ, float scale);
void Visdata_BuildFrustumPlanes(void *planes, Vec3 *eye, Vec3 *c0, Vec3 *c1, Vec3 *c2, Vec3 *c3);
int32_t Visdata_ContainsPoint(float (*planes)[4], float *point);
int32_t Visdata_TestBoxAgainstFrustum(float (*planes)[4], float *bounds);
float Visdata_GetPlaneSegmentFraction(float *plane, float *start, float *end);
float Visdata_EvaluatePlaneAtPoint(float *plane, float *point);

/* Points and vectors. */
void Graphu64_TransformPoint(void *matrix, void *in, void *out);
void Graphu64_TransformPoints(float *matrix, float *in, float *out, uint32_t count);
void Graphu64_ProjectPoint(void *matrix, void *in, Vec3 *out);
void Graphu64_TransformDirection(void *matrix, void *in, void *out);
void Graphu64_TransformDirectionTranspose(void *matrix, void *in, void *out);
void Graphu64_TransformBoundingBox(float matrix[4][4], Bounds *box, Bounds *out);
void Graphu64_MultiplyVectorComponents(Vec3 *out, Vec3 *left, Vec3 *right);
void Graphu64_AddVec3(Vec3 *out, Vec3 *left, Vec3 *right);
void Graphu64_SubtractVectors(Vec3 *out, Vec3 *left, Vec3 *right);
void Graphu64_ScaleVector(void *out, void *in, float scale);
void Graphu64_InterpolateVector(Vec3 *out, float amount, void *from, void *to);
void Graphu64_CrossVectors(Vec3 *out, Vec3 *left, Vec3 *right);
void Graphu64_NormalizeVec3(float *vector);
void Graphu64_InterpolateAtHeight(Vec3 *out, Vec3 *from, Vec3 *to, float height);
void *Graphu64_ReflectVector(Vec3 *out, Vec3 *in, Vec3 *normal, float restitution);
void *Graphu64_ProjectVectorOntoPlane(Vec3 *out, Vec3 *in, Vec3 *normal);
Vec3 Graphu64_ProjectVectorPreservingLength(Vec3 *in, Vec3 *normal);
Vec3 *Graphu64_ProjectOntoCrossNormal(Vec3 *out, Vec3 *value, Vec3 *first, Vec3 *second);
int32_t Graphu64_LimitVectorLength(float *vector, float maximum);
void Graphu64_ClampMotionLength(Vec3 *motion, float maximum);
float Graphu64_GetSquaredDistance(float *first, float *second);
float Graphu64_GetPointDistance(float *first, float *second);
void Graphu64_InitializeEdge(void *edge, void *start, void *end);
void Graphu64_NormalizeEdgeHorizontal(Edge *edge);
void Graphu64_NormalizeEdgeDirection(Edge *edge);
int32_t Graphu64_GetHorizontalIntersectionParameter(float *edge, float *other, float *out);
int32_t Graphu64_IsPointOnPositiveEdgeSide(void *edge, void *point);

/* Angles and decay. */
float Graphu64_GetHorizontalAngle(Vec3 *direction);
float Graphu64_GetVerticalAngle(float *delta);
float Graphu64_GetAngleDistance(float target, float current);
float Graphu64_InterpolateWrappedValue(float fraction, float first, float second);
float Graphu64_GetWrappedDifference(float first, float second);
void Graphu64_WrapPeriodicValue(float *value);
float Graphu64_NegateWrappedValue(float value);
float Graphu64_GetNegatedWrappedDifference(float first, float second);
float Graphu64_ArcCos(float cosine);
float Graphu64_IntegrateBoundedValue(float value, float velocity, float limit, float frameStep);
float Graphu64_DecayToZero(float value, float rate, float frameStep);
float Graphu64_ApproachValue(float current, float target, float rate, float frameStep);
void Graphu64_EaseValueToward(float *value, float target, float rate, float frameStep);
int32_t Graphu64_IntegrateBoundedInteger(int32_t value, int32_t velocity, int32_t limit);
int32_t Graphu64_UpdateCountdown(float *countdown);

/* Quaternions. */
void MultiplyQuaternions(void *product, void *left, void *right);
void Graphu64_NormalizeQuaternion(float *rotation);
void MatrixFromQuaternion(float *rotation, float *matrix);
void Graphu64_InterpolateQuaternionComponents(void *out, float amount, void *from, void *to);
void Graphu64_ApproachQuaternion(Quat *rotation, Quat *target, float frameStep);
void Graphu64_InterpolateQuaternionArc(Quat *out, float amount, Quat *from, Quat *to);
void Graphu64_InterpolateQuaternionWithLinearFallback(Quat *out, float amount, Quat *from,
                                                      Quat *to);
Quat Graphu64_BuildDirectionQuaternion(Vec3 *direction);

/* The largest float run a check reads: the six frustum planes. */
#define MATH_MAX_FLOATS 24

/* The callers pass the first member of a float struct, so the whole run is copied out before it is
 * indexed. */
static inline void Math_Load(float (*out)[MATH_MAX_FLOATS], const float *values, size_t count) {
    Test_Check(count <= MATH_MAX_FLOATS, "float run fits");
    memcpy(*out, values, count * sizeof(float));
}

static inline int Math_Finite(const float *values, size_t count) {
    float copy[MATH_MAX_FLOATS] = {0};
    Math_Load(&copy, values, count);
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(copy[i]))
            return 0;
    return 1;
}

static inline void Math_CheckNear(float actual, float expected, float tolerance, const char *what) {
    if (!(fabsf(actual - expected) <= tolerance)) {
        (void)fprintf(stderr, "%s: got %.9g, expected %.9g within %g\n", what, (double)actual,
                      (double)expected, (double)tolerance);
        Test_Check(false, what);
    }
}

static inline void Math_CheckArray(const float *actual, const float *expected, size_t count,
                                   float tolerance, const char *what) {
    float got[MATH_MAX_FLOATS] = {0}, want[MATH_MAX_FLOATS] = {0};
    Math_Load(&got, actual, count);
    Math_Load(&want, expected, count);
    for (size_t i = 0; i < count; ++i)
        Math_CheckNear(got[i], want[i], tolerance, what);
}

static inline float Vec3_Length(Vec3 v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

static inline float Vec3_Dot(Vec3 a, Vec3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static inline Quat Quat_AxisAngle(Vec3 axis, float angle) {
    const float scale = sinf(angle * 0.5F) / Vec3_Length(axis);
    return (Quat){axis.x * scale, axis.y * scale, axis.z * scale, cosf(angle * 0.5F)};
}

#endif
