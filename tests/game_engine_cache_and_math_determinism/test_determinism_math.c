/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The matrix, vector, quaternion, angle and easing units give bit identical results. Every output
 * buffer is poisoned before the call, so an element a function leaves unwritten changes the digest.
 */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MTX.H"
#include "COMMON/PACKED.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/VECTOR4F.H"
#include "TYPES.H"
#include "qcommon/com_rng.h"

#include "determinism.h"

/* The engine's own declarations of these units are scattered or missing. */
extern void BuildDirectionMatrix(Mtx *m, CVector3 *direction);
extern void BuildPitchMatrix(void *matrix, f32 angle);
extern void BuildYawMatrix(void *matrix, f32 angle);
extern void BuildRollMatrix(void *matrix, f32 angle);
extern void PitchMatrix(void *matrix, f32 angle);
extern void YawMatrix(void *matrix, f32 angle);
extern void RollMatrix(void *matrix, f32 angle);
extern void PitchMatrixLocal(void *matrix, f32 angle);
extern void YawMatrixLocal(void *matrix, f32 angle);
extern void RollMatrixLocal(void *matrix, f32 angle);
extern void TranslateMatrix(char *matrix, float x, float y, float z);
extern void TranslateMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
extern void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
extern void MatrixFromQuaternion(f32 *quaternion, f32 *matrix);
extern void MultiplyQuaternions(void *product, void *left, void *right);
extern f32 Defs_CosineEase(f32 fraction);

extern void Graphu64_TransposeMatrixBasis(f32 *destination, f32 *source);
extern void Graphu64_BuildPlaneProjectionMatrix(void *projection, void *direction, f32 plane);
extern void Graphu64_GetMatrixTranslation(char *matrix, float *output);
extern void Graphu64_GetMatrixScale(void *matrix, f32 *scale);
extern void Graphu64_CopyScaledMatrix(f32 *destination, f32 *source, f32 x, f32 y, f32 z);
extern void Graphu64_ScaleMatrixWorld(void *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_CopySwappedMatrixBasis(f32 *destination, f32 *source);
extern void Graphu64_CopySwappedMatrixCoordinates(f32 *destination, f32 *source);
extern void Graphu64_IdentityMatrix(void *matrix);
extern void Graphu64_BuildTranslationMatrix(void *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_BuildScaleMatrix(void *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_BuildAxisAngleMatrix(f32 (*matrix)[4], f32 theta, f32 x, f32 y, f32 z);
extern void Graphu64_MatrixFromEulerXYZ(f32 *matrix, f32 x, f32 y, f32 z);
extern void Graphu64_InvertAffineMatrix(f32 *out, f32 *matrix);
extern void Graphu64_ComputeViewMatrix(MatrixF *matrix, CVector3 *eye, CVector3 *target,
                                       CVector3 *up);
extern void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right);
extern void Graphu64_MultiplyMatrices(f32 *out, f32 *left, f32 *right);
extern void Graphu64_ClampMatrixToFixedRange(f32 *matrix);
extern void GraphU64_PackFixedMatrix(f32 *source, PackedMatrixWords *destination);
extern void Graphu64_ConvertMatrixToFixed(f32 *source, PackedMatrixWords *destination);
extern void Graphu64_UnpackFixedMatrix(f32 *destination, PackedMatrixWords *source);
extern void Graphu64_ConvertMatrixToFloat(f32 *destination, PackedMatrixWords *source);
extern void Graphu64_TransformPoint(void *matrix, void *point, void *out);
extern void Graphu64_TransformPoints(f32 *matrix, f32 *in, f32 *out, u32 count);
extern void Graphu64_ProjectPoint(void *matrix, void *point, CVector3 *out);
extern void Graphu64_TransformDirection(void *matrix, void *direction, void *out);
extern void Graphu64_TransformDirectionTranspose(void *matrix, void *direction, void *out);

extern void Graphu64_AddVec3(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_SubtractVectors(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern void Graphu64_MultiplyVectorComponents(CVector3 *result, CVector3 *left, CVector3 *right);
extern void Graphu64_ScaleVector(void *out, void *in, f32 scale);
extern void Graphu64_InterpolateVector(CVector3 *result, f32 t, void *a, void *b);
extern void Graphu64_InterpolateAtHeight(CVector3 *out, CVector3 *a, CVector3 *b, f32 y);
extern void *Graphu64_ReflectVector(CVector3 *result, CVector3 *remaining, CVector3 *normal,
                                    f32 restitution);
extern void *Graphu64_ProjectVectorOntoPlane(CVector3 *result, CVector3 *remaining,
                                             CVector3 *normal);
extern CVector3 Graphu64_ProjectVectorPreservingLength(CVector3 *remaining, CVector3 *normal);
extern void Graphu64_NormalizeVec3(f32 *vector);
extern s32 Graphu64_LimitVectorLength(f32 *vector, f32 maximum);
extern void Graphu64_ClampMotionLength(CVector3 *motion, f32 maximum);
extern f32 Graphu64_GetSquaredDistance(f32 *a, f32 *b);
extern f32 Graphu64_GetPointDistance(f32 *a, f32 *b);
extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);
extern f32 Graphu64_GetVerticalAngle(f32 *delta);
extern CVector3 Graphu64_BlendRandomDirection(CVector3 *in, f32 amount);
extern CVector3 Graphu64_BlendRandomXDirection(CVector3 *in, f32 amount);
extern CVector3 Graphu64_BlendRandomYDirection(CVector3 *in, f32 amount);
extern CVector3 *Graphu64_BlendRandomZDirection(CVector3 *out, CVector3 *in, f32 amount);

extern void Graphu64_NormalizeQuaternion(f32 *rotation);
extern void Graphu64_InterpolateQuaternionComponents(void *out, f32 t, void *a, void *b);
extern void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b);
extern void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a,
                                                             CQuatern *b);
extern CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *input);
extern void Graphu64_ApproachQuaternion(CQuatern *rotation, CQuatern *target, f32 frameStep);

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern f32 Graphu64_ApproachValue(f32 current, f32 target, f32 rate, f32 frameStep);
extern f32 Graphu64_DecayToZero(f32 value, f32 rate, f32 frameStep);
extern f32 Graphu64_IntegrateBoundedValue(f32 value, f32 velocity, f32 limit, f32 frameStep);
extern s32 Graphu64_IntegrateBoundedInteger(s32 value, s32 velocity, s32 limit);
extern s32 Graphu64_UpdateCountdown(f32 *countdown);
extern f32 Graphu64_ArcCos(f32 cosine);
extern f32 Graphu64_InterpolateWrappedValue(f32 fraction, f32 first, f32 second);
extern f32 Graphu64_GetWrappedDifference(f32 first, f32 second);
extern f32 Graphu64_GetNegatedWrappedDifference(f32 a, f32 b);
extern f32 Graphu64_NegateWrappedValue(f32 value);
extern f32 Graphu64_GetAngleDistance(f32 target, f32 current);

/* Digests a result, then poisons it for the next call. */
#define TAKE(object)                                                                               \
    do {                                                                                           \
        digest_bytes(digest, &(object), sizeof(object));                                           \
        memset(&(object), digest->poison, sizeof(object));                                         \
    } while (0)

static CVector3 next_vector(Digest *digest, f32 range) {
    CVector3 v;
    v.x = next_float(digest, range);
    v.y = next_float(digest, range);
    v.z = next_float(digest, range);
    return v;
}

static CQuatern next_quaternion(Digest *digest) {
    CQuatern q;
    q.x = next_float(digest, 1.0f);
    q.y = next_float(digest, 1.0f);
    q.z = next_float(digest, 1.0f);
    q.w = 1.0f + next_float(digest, 0.5f);
    Graphu64_NormalizeQuaternion((f32 *)&q);
    return q;
}

static void matrix_round(Digest *digest, ScreenSize size) {
    const f32 width = (f32)size.width;
    const f32 height = (f32)size.height;
    const f32 angle = next_float(digest, 7.0f);
    CVector3 eye = next_vector(digest, width);
    CVector3 target = next_vector(digest, height);
    CVector3 up = {0.0f, 1.0f, 0.0f};
    CVector3 axis = next_vector(digest, 1.0f);
    CVector3 point = next_vector(digest, width);
    CVector3 out;
    f32 a[16];
    f32 b[16];
    f32 m[16];
    f32 look[4][4];
    MatrixF view;
    PackedMatrixWords words;

    target.x += 1.0f + width; /* never on the eye */
    Graphu64_NormalizeVec3((f32 *)&axis);
    memset(m, digest->poison, sizeof m);
    memset(&out, digest->poison, sizeof out);
    memset(look, digest->poison, sizeof look);
    memset(&view, digest->poison, sizeof view);
    memset(&words, digest->poison, sizeof words);

    Graphu64_MatrixFromEulerXYZ(a, angle, next_float(digest, 3.0f), next_float(digest, 3.0f));
    digest_bytes(digest, a, sizeof a);
    Graphu64_BuildAxisAngleMatrix((f32(*)[4])b, angle, axis.x, axis.y, axis.z);
    b[12] = point.x;
    b[13] = point.y;
    b[14] = point.z;
    digest_bytes(digest, b, sizeof b);

    Graphu64_BuildLookAtMatrix(look, eye.x, eye.y, eye.z, target.x, target.y, target.z, up.x, up.y,
                               up.z);
    TAKE(look);
    Graphu64_ComputeViewMatrix(&view, &eye, &target, &up);
    TAKE(view);
    Graphu64_MultiplyAffineMatrices(m, a, b);
    TAKE(m);
    Graphu64_MultiplyMatrices(m, a, b);
    TAKE(m);
    Graphu64_InvertAffineMatrix(m, b);
    TAKE(m);
    Graphu64_TransposeMatrixBasis(m, b);
    TAKE(m);
    Graphu64_CopyScaledMatrix(m, b, width, height, 0.5f);
    TAKE(m);
    Graphu64_CopySwappedMatrixBasis(m, b);
    TAKE(m);
    Graphu64_CopySwappedMatrixCoordinates(m, b);
    TAKE(m);
    Graphu64_IdentityMatrix(m);
    TAKE(m);
    Graphu64_BuildTranslationMatrix(m, width, height, angle);
    TAKE(m);
    Graphu64_BuildScaleMatrix(m, width, height, angle);
    TAKE(m);
    Graphu64_BuildPlaneProjectionMatrix(m, &up, height);
    TAKE(m);
    BuildPitchMatrix(m, angle);
    TAKE(m);
    BuildYawMatrix(m, angle);
    TAKE(m);
    BuildRollMatrix(m, angle);
    TAKE(m);
    BuildDirectionMatrix((Mtx *)m, &axis);
    TAKE(m);
    MatrixFromQuaternion((f32 *)&(CQuatern){axis.x, axis.y, axis.z, angle}, m);
    TAKE(m);

    memcpy(m, a, sizeof m);
    TranslateMatrixLocal(m, point.x, point.y, point.z);
    ScaleMatrixLocal(m, width, height, 2.0f);
    PitchMatrixLocal(m, angle);
    YawMatrixLocal(m, angle);
    RollMatrixLocal(m, angle);
    PitchMatrix(m, angle);
    YawMatrix(m, angle);
    RollMatrix(m, angle);
    Graphu64_ScaleMatrixWorld(m, 0.5f, 0.25f, 0.125f);
    TranslateMatrix((char *)m, width, height, angle);
    Graphu64_ClampMatrixToFixedRange(m);
    Graphu64_ConvertMatrixToFixed(m, &words);
    digest_bytes(digest, &words, sizeof words);
    Graphu64_UnpackFixedMatrix(m, &words);
    TAKE(m);
    Graphu64_ConvertMatrixToFloat(m, &words);
    TAKE(m);
    GraphU64_PackFixedMatrix(b, &words);
    TAKE(words);

    Graphu64_GetMatrixScale(b, (f32 *)&out);
    TAKE(out);
    Graphu64_GetMatrixTranslation((char *)b, (f32 *)&out);
    TAKE(out);
    Graphu64_TransformPoint(a, &point, &out);
    TAKE(out);
    Graphu64_TransformPoints(b, (f32 *)&point, (f32 *)&out, 1);
    TAKE(out);
    Graphu64_ProjectPoint(b, &point, &out);
    TAKE(out);
    Graphu64_TransformDirection(a, &point, &out);
    TAKE(out);
    Graphu64_TransformDirectionTranspose(a, &point, &out);
    TAKE(out);
}

static void vector_round(Digest *digest, ScreenSize size) {
    CVector3 a = next_vector(digest, (f32)size.width);
    CVector3 b = next_vector(digest, (f32)size.height);
    CVector3 n = next_vector(digest, 1.0f);
    CVector3 out;
    Graphu64_NormalizeVec3((f32 *)&n);
    memset(&out, digest->poison, sizeof out);

    Graphu64_AddVec3(&out, &a, &b);
    TAKE(out);
    Graphu64_SubtractVectors(&out, &a, &b);
    TAKE(out);
    Graphu64_CrossVectors(&out, &a, &b);
    TAKE(out);
    Graphu64_MultiplyVectorComponents(&out, &a, &b);
    TAKE(out);
    Graphu64_ScaleVector(&out, &a, b.x);
    TAKE(out);
    Graphu64_InterpolateVector(&out, 0.37f, &a, &b);
    TAKE(out);
    Graphu64_InterpolateAtHeight(&out, &a, &b, n.y);
    TAKE(out);
    Graphu64_ReflectVector(&out, &a, &n, 0.6f);
    TAKE(out);
    Graphu64_ProjectVectorOntoPlane(&out, &a, &n);
    TAKE(out);
    out = Graphu64_ProjectVectorPreservingLength(&a, &n);
    TAKE(out);
    digest_int(digest, Graphu64_LimitVectorLength((f32 *)&a, (f32)size.height));
    Graphu64_ClampMotionLength(&b, (f32)size.width);
    TAKE(a);
    a = next_vector(digest, (f32)size.width);
    digest_bytes(digest, &b, sizeof b);
    digest_float(digest, Graphu64_GetSquaredDistance((f32 *)&a, (f32 *)&b));
    digest_float(digest, Graphu64_GetPointDistance((f32 *)&a, (f32 *)&b));
    digest_float(digest, Graphu64_GetHorizontalAngle(&a));
    digest_float(digest, Graphu64_GetVerticalAngle((f32 *)&a));
    out = Graphu64_BlendRandomDirection(&a, 0.25f);
    TAKE(out);
    out = Graphu64_BlendRandomXDirection(&a, 0.25f);
    TAKE(out);
    out = Graphu64_BlendRandomYDirection(&a, 0.25f);
    TAKE(out);
    Graphu64_BlendRandomZDirection(&out, &a, 0.25f);
    TAKE(out);
}

static void quaternion_round(Digest *digest) {
    CQuatern a = next_quaternion(digest);
    CQuatern b = next_quaternion(digest);
    CQuatern out;
    CVector3 direction = next_vector(digest, 1.0f);
    const f32 amount = (f32)(next_input(digest) % 1001u) / 1000.0f;
    memset(&out, digest->poison, sizeof out);

    MultiplyQuaternions(&out, &a, &b);
    TAKE(out);
    Graphu64_InterpolateQuaternionComponents(&out, amount, &a, &b);
    TAKE(out);
    Graphu64_InterpolateQuaternionArc(&out, amount, &a, &b);
    TAKE(out);
    Graphu64_InterpolateQuaternionWithLinearFallback(&out, amount, &a, &b);
    TAKE(out);
    out = Graphu64_BuildDirectionQuaternion(&direction);
    TAKE(out);
    Graphu64_ApproachQuaternion(&a, &b, g_frameElapsedTime);
    TAKE(a);
}

/* Angles and easing, stepped a whole second at the tick rate. */
static void easing_round(Digest *digest, int hz) {
    f32 value = next_float(digest, 7.0f);
    const f32 target = next_float(digest, 7.0f);
    f32 eased = value;
    f32 approached = value;
    f32 decayed = value;
    f32 bounded = value;
    f32 countdown = 0.5f;
    s32 whole = 0;
    g_frameElapsedTime = 60.0f / (f32)hz;
    for (int tick = 0; tick < hz; tick++) {
        Graphu64_EaseValueToward(&eased, target, 0.05f, g_frameElapsedTime);
        approached = Graphu64_ApproachValue(approached, target, 0.1f, g_frameElapsedTime);
        decayed = Graphu64_DecayToZero(decayed, 0.1f, g_frameElapsedTime);
        bounded = Graphu64_IntegrateBoundedValue(bounded, target, 5.0f, g_frameElapsedTime);
        whole = Graphu64_IntegrateBoundedInteger(whole, 1337, 20000);
        digest_int(digest, Graphu64_UpdateCountdown(&countdown));
        digest_float(digest, eased);
        digest_float(digest, approached);
        digest_float(digest, decayed);
        digest_float(digest, bounded);
        digest_int(digest, whole);
        const f32 fraction = (f32)tick / (f32)hz;
        digest_float(digest, Defs_CosineEase(fraction));
        digest_float(digest, Graphu64_ArcCos(2.0f * fraction - 1.0f));
        digest_float(digest, Graphu64_InterpolateWrappedValue(fraction, value, target));
        digest_float(digest, Graphu64_GetWrappedDifference(value, eased));
        digest_float(digest, Graphu64_GetNegatedWrappedDifference(value, eased));
        digest_float(digest, Graphu64_NegateWrappedValue(value + fraction));
        digest_float(digest, Graphu64_GetAngleDistance(value, eased));
    }
}

static void math_scenario(Digest *digest) {
    Com_RngReseed(digest->state);
    for (int s = 0; s < COUNT_OF(k_sizes); s++) {
        for (int round = 0; round < 16; round++) {
            matrix_round(digest, k_sizes[s]);
            vector_round(digest, k_sizes[s]);
            quaternion_round(digest);
        }
    }
    for (int r = 0; r < COUNT_OF(k_tickRates); r++) {
        easing_round(digest, k_tickRates[r]);
    }
}

static const DeterminismCase k_cases[] = {
    CASE(math_scenario, "the math units give one result"),
};

int main(int argc, char **argv) {
    return determinism_main(argc, argv, k_cases, COUNT_OF(k_cases));
}
