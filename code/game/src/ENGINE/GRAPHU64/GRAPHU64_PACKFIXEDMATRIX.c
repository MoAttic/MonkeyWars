#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include "include_asm.h"
#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "ENGINE/GRAPHU64/GRAPHU64_PACKFIXEDMATRIX.H"

/* Transforms an axis-aligned box by a matrix: starts the new minimum and maximum at the matrix translation and, for every matrix entry, adds the smaller of its products with the old minimum and maximum to the new minimum and the larger to the new maximum. */

void Graphu64_TransformBoundingBox(f32 m[4][4], ModelBoundingBox *box, ModelBoundingBox *out) {
    f32 min[3];
    f32 max[3];
    f32 newMin[3];
    f32 newMax[3];
    f32 a;
    f32 b;
    s32 i;
    s32 j;

    min[0] = box->min[0];
    min[1] = box->min[1];
    min[2] = box->min[2];
    max[0] = box->max[0];
    max[1] = box->max[1];
    max[2] = box->max[2];
    newMin[0] = newMax[0] = m[3][0];
    newMin[1] = newMax[1] = m[3][1];
    newMin[2] = newMax[2] = m[3][2];
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            a = m[j][i] * min[j];
            b = m[j][i] * max[j];
            if (a < b) {
                newMin[i] += a;
                newMax[i] += b;
            } else {
                newMin[i] += b;
                newMax[i] += a;
            }
        }
    }
    out->min[0] = newMin[0];
    out->min[1] = newMin[1];
    out->min[2] = newMin[2];
    out->max[0] = newMax[0];
    out->max[1] = newMax[1];
    out->max[2] = newMax[2];
}


/**
 * Invert a row-major affine 4x4 transform, copying singular inputs unchanged.
 *
 * @name CMtxF__Invert
 * @param out Destination for the 16-float inverse; it must not overlap `m`.
 * @param m Source matrix stored as four contiguous rows. Its last column is
 *          (0, 0, 0, 1), its final row holds translation, and it transforms
 *          row vectors.
 *
 * Computes the determinant and adjugate of the upper-left 3x3 linear block,
 * scales them by the reciprocal determinant, then derives the inverse
 * translation as -translation * inverse_linear. If the determinant is exactly
 * zero, all 16 source elements are copied to `out` instead.
 *
 * Game role: Callers invert model or camera transforms so positions can be
 * moved from world space into object-local or view space for spatial and
 * rendering calculations.
 */
void Graphu64_InvertAffineMatrix(f32 *out, f32 *m) {
    f32 determinant;
    f32 reciprocalDeterminant;
    f32 m01TimesM22;
    f32 m00TimesM12;
    f32 inverseTranslationZNumeratorPartial;
    f32 affineHomogeneousOne;

    determinant = m[0] * m[5] * m[10]
                - m[0] * m[9] * m[6]
                - m[4] * m[1] * m[10]
                + m[4] * m[9] * m[2]
                + m[8] * m[1] * m[6]
                - m[8] * m[5] * m[2];

    if (determinant == 0.0f) {
        out[0] = m[0];
        out[1] = m[1];
        out[2] = m[2];
        out[3] = m[3];
        out[4] = m[4];
        out[5] = m[5];
        out[6] = m[6];
        out[7] = m[7];
        out[8] = m[8];
        out[9] = m[9];
        out[10] = m[10];
        out[11] = m[11];
        out[12] = m[12];
        out[13] = m[13];
        out[14] = m[14];
        out[15] = m[15];
        return;
    }

    affineHomogeneousOne = g_directionMatrixUnitConstants_de[0];
    reciprocalDeterminant = affineHomogeneousOne / determinant;
    out[0] = (m[5] * m[10] - m[9] * m[6]) * reciprocalDeterminant;
    m01TimesM22 = m[1] * m[10];
    out[1] = (m[9] * m[2] - m01TimesM22) * reciprocalDeterminant;
    out[2] = (m[1] * m[6] - m[5] * m[2]) * reciprocalDeterminant;
    out[3] = 0.0f;
    out[4] = (-m[4] * m[10] + m[8] * m[6]) * reciprocalDeterminant;
    out[5] = (m[0] * m[10] - m[8] * m[2]) * reciprocalDeterminant;
    m00TimesM12 = m[0] * m[6];
    out[6] = (m[4] * m[2] - m00TimesM12) * reciprocalDeterminant;
    out[7] = 0.0f;
    out[8] = -(-m[4] * m[9] + m[8] * m[5]) * reciprocalDeterminant;
    out[9] = (-m[0] * m[9] + m[8] * m[1]) * reciprocalDeterminant;
    out[10] = -(-m[0] * m[5] + m[4] * m[1]) * reciprocalDeterminant;
    out[11] = 0.0f;
    out[12] = (-m[4] * m[9] * m[14]
             + m[4] * m[10] * m[13]
             + m[8] * m[5] * m[14]
             - m[8] * m[6] * m[13]
             - m[12] * m[5] * m[10]
             + m[12] * m[9] * m[6]) * reciprocalDeterminant;
    out[13] = (m[0] * m[9] * m[14]
             - m[0] * m[10] * m[13]
             - m[8] * m[1] * m[14]
             + m[8] * m[2] * m[13]
             + m[12] * m[1] * m[10]
             - m[12] * m[9] * m[2]) * reciprocalDeterminant;
    inverseTranslationZNumeratorPartial = m[0] * m[5] * m[14]
                                        - m[0] * m[6] * m[13]
                                        - m[4] * m[1] * m[14]
                                        + m[4] * m[2] * m[13]
                                        + m[12] * m[1] * m[6];
    out[14] = (m[12] * m[5] * m[2] - inverseTranslationZNumeratorPartial) * reciprocalDeterminant;
    out[15] = affineHomogeneousOne;
}

/* Builds a look-at view matrix from an eye position, a target and an up vector: the forward axis is the normalised direction from the target back to the eye, the right axis the normalised cross product of up and forward, the true up axis their normalised cross product, each written as a matrix column with the negated eye projections as the translation row, falling back to the x axis when forward or right degenerate. */

extern void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b);
extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);

void Graphu64_ComputeViewMatrix(MatrixF *mtx, CVector3 *eye, CVector3 *target, CVector3 *up) {
    CVector3 upward;
    CVector3 forward;
    CVector3 right;
    f32 length;

    Graphu64_SubtractVectors(&forward, target, eye);
    length = sqrtf(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z);
    if (0.001f < length) {
        length = -1.0f / length;
        forward.x *= length;
        forward.y *= length;
        forward.z *= length;
    } else {
        forward.x = 1.0f;
        forward.y = 0.0f;
        forward.z = 0.0f;
    }

    Graphu64_CrossVectors(&right, up, &forward);
    length = sqrtf(right.x * right.x + right.y * right.y + right.z * right.z);
    if (0.001f < length) {
        length = 1.0f / length;
        right.x *= length;
        right.y *= length;
        right.z *= length;
    } else {
        right.x = 1.0f;
        right.y = 0.0f;
        right.z = 0.0f;
    }

    Graphu64_CrossVectors(&upward, &forward, &right);
    /* The fallback axes can be parallel, which leaves a zero cross product: keep it instead of dividing by zero. */
    length = sqrtf(upward.x * upward.x + upward.y * upward.y + upward.z * upward.z);
    if (length != 0.0f) {
        length = 1.0f / length;
        upward.x *= length;
        upward.y *= length;
        upward.z *= length;
    }

    mtx->m[0][0] = right.x;
    mtx->m[1][0] = right.y;
    mtx->m[2][0] = right.z;
    mtx->m[3][0] = -(eye->x * right.x + eye->y * right.y + eye->z * right.z);
    mtx->m[0][1] = upward.x;
    mtx->m[1][1] = upward.y;
    mtx->m[2][1] = upward.z;
    mtx->m[3][1] = -(eye->x * upward.x + eye->y * upward.y + eye->z * upward.z);
    mtx->m[0][2] = forward.x;
    mtx->m[1][2] = forward.y;
    mtx->m[2][2] = forward.z;
    mtx->m[3][2] = -(eye->x * forward.x + eye->y * forward.y + eye->z * forward.z);
    mtx->m[0][3] = 0.0f;
    mtx->m[1][3] = 0.0f;
    mtx->m[2][3] = 0.0f;
    mtx->m[3][3] = 1.0f;
}

/** Multiply two affine 4x4 matrices into the output matrix. */
void Graphu64_MultiplyAffineMatrices(f32 *out, f32 *left, f32 *right)
{
    out[0] = (left[0] * right[0]) + (left[1] * right[4]) + (left[2] * right[8]);
    out[1] = (left[0] * right[1]) + (left[1] * right[5]) + (left[2] * right[9]);
    out[2] = (left[0] * right[2]) + (left[1] * right[6]) + (left[2] * right[10]);
    out[4] = (left[4] * right[0]) + (left[5] * right[4]) + (left[6] * right[8]);
    out[5] = (left[4] * right[1]) + (left[5] * right[5]) + (left[6] * right[9]);
    out[6] = (left[4] * right[2]) + (left[5] * right[6]) + (left[6] * right[10]);
    out[8] = (left[8] * right[0]) + (left[9] * right[4]) + (left[10] * right[8]);
    out[9] = (left[8] * right[1]) + (left[9] * right[5]) + (left[10] * right[9]);
    out[10] = (left[8] * right[2]) + (left[9] * right[6]) + (left[10] * right[10]);
    out[12] = (left[12] * right[0]) + (left[13] * right[4]) +
              (left[14] * right[8]) + right[12];
    out[13] = (left[12] * right[1]) + (left[13] * right[5]) +
              (left[14] * right[9]) + right[13];
    out[14] = (left[12] * right[2]) + (left[13] * right[6]) +
              (left[14] * right[10]) + right[14];
    out[3] = out[7] = out[11] = 0.0f;
    out[15] = g_matrixUnpackHomogeneousScale;
}
/** Multiply two column-addressed 4x4 matrices into the output matrix. */
void Graphu64_MultiplyMatrices(f32 *out, f32 *left, f32 *right)
{
    out[0] = (left[0] * right[0]) + (left[1] * right[4]) + (left[2] * right[8]) + (left[3] * right[12]);
    out[1] = (left[0] * right[1]) + (left[1] * right[5]) + (left[2] * right[9]) + (left[3] * right[13]);
    out[2] = (left[0] * right[2]) + (left[1] * right[6]) + (left[2] * right[10]) + (left[3] * right[14]);
    out[3] = (left[0] * right[3]) + (left[1] * right[7]) + (left[2] * right[11]) + (left[3] * right[15]);
    out[4] = (left[4] * right[0]) + (left[5] * right[4]) + (left[6] * right[8]) + (left[7] * right[12]);
    out[5] = (left[4] * right[1]) + (left[5] * right[5]) + (left[6] * right[9]) + (left[7] * right[13]);
    out[6] = (left[4] * right[2]) + (left[5] * right[6]) + (left[6] * right[10]) + (left[7] * right[14]);
    out[7] = (left[4] * right[3]) + (left[5] * right[7]) + (left[6] * right[11]) + (left[7] * right[15]);
    out[8] = (left[8] * right[0]) + (left[9] * right[4]) + (left[10] * right[8]) + (left[11] * right[12]);
    out[9] = (left[8] * right[1]) + (left[9] * right[5]) + (left[10] * right[9]) + (left[11] * right[13]);
    out[10] = (left[8] * right[2]) + (left[9] * right[6]) + (left[10] * right[10]) + (left[11] * right[14]);
    out[11] = (left[8] * right[3]) + (left[9] * right[7]) + (left[10] * right[11]) + (left[11] * right[15]);
    out[12] = (left[12] * right[0]) + (left[13] * right[4]) + (left[14] * right[8]) + (left[15] * right[12]);
    out[13] = (left[12] * right[1]) + (left[13] * right[5]) + (left[14] * right[9]) + (left[15] * right[13]);
    out[14] = (left[12] * right[2]) + (left[13] * right[6]) + (left[14] * right[10]) + (left[15] * right[14]);
    out[15] = (left[12] * right[3]) + (left[13] * right[7]) + (left[14] * right[11]) + (left[15] * right[15]);
}

/** Converts one matrix element to signed 16.16 fixed point, truncating toward zero and saturating at the s32 limits. */
static s32 Graphu64_ElementToFixed(f32 value) {
    double scaled = (double)value * 65536.0;
    if (isnan(scaled) || scaled >= 2147483647.0) return INT32_MAX;
    if (scaled <= -2147483648.0) return INT32_MIN;
    return (s32)scaled;
}

/** Writes a float matrix as the split whole and fraction words of a 16.16 fixed matrix. */
static void Graphu64_MatrixToFixedWords(f32 mf[4][4], PackedMatrixWords *dst) {
    for (int index = 0; index < 16; index += 2) {
        u32 even = (u32)Graphu64_ElementToFixed(mf[index / 4][index % 4]);
        u32 odd = (u32)Graphu64_ElementToFixed(mf[index / 4][index % 4 + 1]);
        dst->upper[index / 2] = (even & 0xFFFF0000U) | (odd >> 16U);
        dst->lower[index / 2] = (even << 16U) | (odd & 0xFFFFU);
    }
}

void GraphU64_PackFixedMatrix(f32 *src, PackedMatrixWords *dst) {
    /* Bounded signed 16.16 conversion of the whole matrix. */
    Graphu64_MatrixToFixedWords((f32 (*)[4])src, dst);
}

void Graphu64_ConvertMatrixToFixed(f32 *src, PackedMatrixWords *dst) {
    /* Use bounded signed 16.16 conversion with affine column 3 fixed to (0, 0, 0, 1). */
    f32 affine[4][4];
    affine[0][0] = src[0];
    affine[0][1] = src[1];
    affine[0][2] = src[2];
    affine[0][3] = 0.0f;
    affine[1][0] = src[4];
    affine[1][1] = src[5];
    affine[1][2] = src[6];
    affine[1][3] = 0.0f;
    affine[2][0] = src[8];
    affine[2][1] = src[9];
    affine[2][2] = src[10];
    affine[2][3] = 0.0f;
    affine[3][0] = src[12];
    affine[3][1] = src[13];
    affine[3][2] = src[14];
    affine[3][3] = 1.0f;
    Graphu64_MatrixToFixedWords(affine, dst);
}

/** One pair of fixed elements: the signed 16.16 value made of the upper halves of both words, then of the lower halves. */
static void Graphu64_UnpackPair(f32 *pair, u32 upper, u32 lower, f32 scale) {
    pair[0] = (f32)(s32)((upper & 0xFFFF0000U) | (lower >> 16U)) * scale;
    pair[1] = (f32)(s32)((upper << 16U) | (lower & 0xFFFFU)) * scale;
}

void Graphu64_UnpackFixedMatrix(f32 *dst, PackedMatrixWords *src) {
    f32 scale = g_quaternionMatrixUnitScale;

    for (size_t pair = 0; pair < 8; pair++) {
        Graphu64_UnpackPair(&dst[pair * 2], src->upper[pair], src->lower[pair], scale);
    }
}

/* Unpacks a fixed-point 4x4 matrix held as separate integer and fraction halves into floats scaled by g_quaternionInterpolationUnitScale, zeroing the fourth column and setting the last element to g_matrixAndSlerpUnitConstants. Adapted from Graphu64_UnpackFixedMatrix with the fourth column replaced by zeros and the constant at g_matrixAndSlerpUnitConstants, the third-column integer word used unmasked in the first three rows, the scale constant changed, and the last row computed into a local before the corner store. */

void Graphu64_ConvertMatrixToFloat(f32 *dst, PackedMatrixWords *src) {
    f32 scale = g_quaternionInterpolationUnitScale;
    f32 last;

    for (size_t pair = 0; pair < 6; pair += 2) {
        Graphu64_UnpackPair(&dst[pair * 2], src->upper[pair], src->lower[pair], scale);
        dst[pair * 2 + 2] = (f32)(s32)(src->upper[pair + 1] | (src->lower[pair + 1] >> 16U)) * scale;
        dst[pair * 2 + 3] = 0.0f;
    }
    Graphu64_UnpackPair(&dst[12], src->upper[6], src->lower[6], scale);
    last = (f32)(s32)((src->upper[7] & 0xFFFF0000U) | (src->lower[7] >> 16U)) * scale;
    dst[15] = g_matrixAndSlerpUnitConstants[0];
    dst[14] = last;
}




/** The nearer of a quaternion and its negation, which turn alike, and the cosine between it and the start. */
typedef struct NearerTurn {
    CQuatern end;
    f32 cosine;
} NearerTurn;

/** Picks the end of the shorter arc from one quaternion to another. */
static NearerTurn Graphu64_NearerTurn(const CQuatern *a, const CQuatern *b) {
    const CQuatern negative = {-b->x, -b->y, -b->z, -b->w};
    const f32 dot = (a->x * b->x) + (a->y * b->y) + (a->z * b->z) + (a->w * b->w);
    const f32 negativeDot = (a->x * negative.x) + (a->y * negative.y) +
                            (a->z * negative.z) + (a->w * negative.w);

    if (dot < negativeDot) {
        return (NearerTurn){negative, negativeDot};
    }
    return (NearerTurn){*b, dot};
}

/** Blends along the arc from a quaternion to the end of a turn. The unit is the pooled 1 of the caller. */
static void Graphu64_BlendAlongArc(CQuatern *out, f32 amount, const CQuatern *a, const NearerTurn *turn, f32 unit) {
    const f32 angle = Graphu64_ArcCos(turn->cosine);
    const f32 sine = sinf(angle);

    if (sine == 0.0f) {
        *out = *a;
        return;
    }

    const f32 inverseSine = unit / sine;
    const f32 scaleA = sinf((unit - amount) * angle) * inverseSine;
    const f32 scaleB = sinf(amount * angle) * inverseSine;

    out->x = (scaleA * a->x) + (scaleB * turn->end.x);
    out->y = (scaleA * a->y) + (scaleB * turn->end.y);
    out->z = (scaleA * a->z) + (scaleB * turn->end.z);
    out->w = (scaleA * a->w) + (scaleB * turn->end.w);
}

void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b) {
    const NearerTurn turn = Graphu64_NearerTurn(a, b);

    Graphu64_BlendAlongArc(out, amount, a, &turn, g_matrixAndSlerpUnitConstants[1]);
}

void Graphu64_InterpolateQuaternionWithLinearFallback(CQuatern *out, f32 amount, CQuatern *a, CQuatern *b) {
    const NearerTurn turn = Graphu64_NearerTurn(a, b);

    if (g_quaternionInterpolationThresholdConstants[0] < turn.cosine) {
        f32 magnitude;
        f32 scale;

        out->x = a->x + amount * (turn.end.x - a->x);
        out->y = a->y + amount * (turn.end.y - a->y);
        out->z = a->z + amount * (turn.end.z - a->z);
        out->w = a->w + amount * (turn.end.w - a->w);
        magnitude = sqrtf((out->x * out->x) + (out->y * out->y) +
                                  (out->z * out->z) + (out->w * out->w));
        if (magnitude != 0.0f) {
            scale = g_quaternionInterpolationThresholdConstants[1] / magnitude;
            out->x *= scale;
            out->y *= scale;
            out->z *= scale;
            out->w *= scale;
        }
    } else {
        Graphu64_BlendAlongArc(out, amount, a, &turn, g_quaternionSlerpUnitScale);
    }
}

/** Scales a vector to a length. A vector of no length stays as it is. */
static void Graphu64_ScaleToLength(CVector3 *vector, f32 length) {
    const f32 magnitude = sqrtf((vector->x * vector->x) + (vector->y * vector->y) + (vector->z * vector->z));

    if (magnitude != 0.0f) {
        const f32 scale = length / magnitude;
        vector->x *= scale;
        vector->y *= scale;
        vector->z *= scale;
    }
}

/** Gives the vector a share of the way from one vector to another. */
static CVector3 Graphu64_BlendVectors(const CVector3 *from, const CVector3 *to, f32 amount) {
    CVector3 result;

    result.x = from->x + amount * (to->x - from->x);
    result.y = from->y + amount * (to->y - from->y);
    result.z = from->z + amount * (to->z - from->z);
    return result;
}

CVector3 Graphu64_BlendRandomDirection(CVector3 *in, f32 amount) {
    CVector3 random;

    random.x = (f32)((Graphu64_NextRandom() % 20000) - 10000);
    random.y = (f32)((Graphu64_NextRandom() % 20000) - 10000);
    random.z = (f32)((Graphu64_NextRandom() % 20000) - 10000);
    Graphu64_ScaleToLength(&random, g_randomDirectionNormalizeScale);
    Graphu64_ScaleToLength(in, g_inputDirectionNormalizeScale[0]);
    return Graphu64_BlendVectors(in, &random, amount);
}


CVector3 Graphu64_BlendRandomXDirection(CVector3 *in, f32 amount) {
    CVector3 random;

    random.x = (f32)((Graphu64_NextRandom() % 20000) - 10000) *
               g_inputDirectionNormalizeScale[1];
    random.y = in->y;
    random.z = in->z;
    Graphu64_ScaleToLength(&random, g_randomDirectionPairNormalizeConstants[0]);
    Graphu64_ScaleToLength(in, g_randomDirectionPairNormalizeConstants[1]);
    return Graphu64_BlendVectors(in, &random, amount);
}


CVector3 Graphu64_BlendRandomYDirection(CVector3 *in, f32 amount) {
    CVector3 random;

    random.x = in->x;
    random.y = ((f32)(Graphu64_NextRandom() % 20000) - g_randomDirectionYRangeConstants[0]) * g_randomDirectionYRangeConstants[1];
    random.z = in->z;
    Graphu64_ScaleToLength(&random, g_randomDirectionRotationNormalizeConstants[0]);
    Graphu64_ScaleToLength(in, g_randomDirectionRotationNormalizeConstants[1]);
    return Graphu64_BlendVectors(in, &random, amount);
}


CVector3 *Graphu64_BlendRandomZDirection(CVector3 *out, CVector3 *in, f32 amount) {
    CVector3 random;

    random.x = in->x;
    random.y = in->y;
    random.z = ((f32)(Graphu64_NextRandom() % 20000) - g_randomDirectionZRangeConstants[0]) *
               g_randomDirectionZRangeConstants[1];
    Graphu64_ScaleToLength(&random, g_quaternionNormalizeConstants[0]);
    Graphu64_ScaleToLength(in, g_quaternionNormalizeConstants[1]);
    *out = Graphu64_BlendVectors(in, &random, amount);
    return out;
}






/**
 * Gives the rotation that turns +z onto a direction, about an axis level with the xy plane.
 * @param input The direction, of any length.
 * @return A unit rotation. No direction gives no rotation, and straight back is a half turn about y.
 */
CQuatern Graphu64_BuildDirectionQuaternion(CVector3 *input) {
    const f32 magnitude = sqrtf((input->x * input->x) + (input->y * input->y) + (input->z * input->z));
    if (magnitude == 0.0f) {
        return (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
    }

    const f32 x = input->x / magnitude;
    const f32 y = input->y / magnitude;
    const f32 z = input->z / magnitude;
    const f32 across = sqrtf((x * x) + (y * y));
    /* The arc cosine of z loses small angles near the z axis, where a float cosine stands at 1. A short step turns a
     * homing shot by less than that, so the angle comes from both sides of the triangle. */
    const f32 halfAngle = atan2f(across, z) * 0.5f;
    const f32 sine = sinf(halfAngle);
    g_turretAimSine = sine;
    if (across == 0.0f) {
        return z < 0.0f ? (CQuatern){0.0f, 1.0f, 0.0f, 0.0f} : (CQuatern){0.0f, 0.0f, 0.0f, 1.0f};
    }
    return (CQuatern){-y / across * sine, x / across * sine, 0.0f, cosf(halfAngle)};
}
