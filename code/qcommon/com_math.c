/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_math.h"
#include <float.h>
#include <math.h>
#include <string.h>

static const float acos_samples[1024] = {
#include "com_acos.inc"
};
void Com_Mat4Identity(Com_Mat4 *out) {
    *out = (Com_Mat4){0};
    for (size_t i = 0; i < 4; ++i)
        out->elements[i * 5] = 1;
}
void Com_Mat4Multiply(Com_Mat4 *out, const Com_Mat4 *left, const Com_Mat4 *right) {
    Com_Mat4 result;
    for (size_t column = 0; column < 4; ++column)
        for (size_t row = 0; row < 4; ++row)
            result.elements[column * 4 + row] =
                right->elements[column * 4] * left->elements[row] +
                right->elements[column * 4 + 1] * left->elements[4 + row] +
                right->elements[column * 4 + 2] * left->elements[8 + row] +
                right->elements[column * 4 + 3] * left->elements[12 + row];
    *out = result;
}
static bool finite_matrix(const Com_Mat4 *matrix) {
    for (size_t i = 0; i < 16; ++i)
        if (!isfinite(matrix->elements[i]))
            return false;
    return true;
}
static bool positive(float value) {
    return value > 0 && isfinite(value);
}
bool Com_Mat4InverseAffine(Com_Mat4 *out, const Com_Mat4 *matrix) {
    const float *m = matrix->elements;
    float determinant = m[0] * m[5] * m[10] - m[0] * m[9] * m[6] - m[4] * m[1] * m[10] +
                        m[4] * m[9] * m[2] + m[8] * m[1] * m[6] - m[8] * m[5] * m[2];
    if (!isfinite(determinant) || determinant == 0)
        return false;
    float reciprocal = 1 / determinant;
    Com_Mat4 result = {0};
    float *r = result.elements;
    r[0] = (m[5] * m[10] - m[9] * m[6]) * reciprocal;
    r[1] = (m[9] * m[2] - m[1] * m[10]) * reciprocal;
    r[2] = (m[1] * m[6] - m[5] * m[2]) * reciprocal;
    r[4] = (-m[4] * m[10] + m[8] * m[6]) * reciprocal;
    r[5] = (m[0] * m[10] - m[8] * m[2]) * reciprocal;
    r[6] = (m[4] * m[2] - m[0] * m[6]) * reciprocal;
    r[8] = (m[4] * m[9] - m[8] * m[5]) * reciprocal;
    r[9] = (-m[0] * m[9] + m[8] * m[1]) * reciprocal;
    r[10] = (m[0] * m[5] - m[4] * m[1]) * reciprocal;
    r[12] = -(r[0] * m[12] + r[4] * m[13] + r[8] * m[14]);
    r[13] = -(r[1] * m[12] + r[5] * m[13] + r[9] * m[14]);
    r[14] = -(r[2] * m[12] + r[6] * m[13] + r[10] * m[14]);
    r[15] = 1;
    /* A determinant near zero or a translation past the float range leaves no usable inverse. */
    if (!finite_matrix(&result))
        return false;
    *out = result;
    return true;
}
/** One coordinate of a moved point. row is the first element of its row. */
static float row_point(const float *row, Com_Vec3 p) {
    return row[0] * p.x + row[4] * p.y + row[8] * p.z + row[12];
}
Com_Vec3 Com_Mat4Point(const Com_Mat4 *matrix, Com_Vec3 p) {
    const float *m = matrix->elements;
    return (Com_Vec3){row_point(m, p), row_point(m + 1, p), row_point(m + 2, p)};
}
Com_Quat Com_QuatMultiply(Com_Quat a, Com_Quat b) {
    return (Com_Quat){((a.w * b.x) - (a.z * b.y)) + (a.y * b.z) + (a.x * b.w),
                      ((a.z * b.x) + (a.w * b.y)) - (a.x * b.z) + (a.y * b.w),
                      (-a.y * b.x) + (a.x * b.y) + (a.w * b.z) + (a.z * b.w),
                      ((-a.x * b.x) - (a.y * b.y)) - (a.z * b.z) + (a.w * b.w)};
}
void Com_QuatMatrix(Com_Mat4 *out, Com_Quat q) {
    float xx = q.x * q.x, yy = q.y * q.y, zz = q.z * q.z, ww = q.w * q.w;
    float xy = (q.x + q.x) * q.y, wz = (q.w + q.w) * q.z;
    float xz = (q.x + q.x) * q.z, wy = (q.w + q.w) * q.y;
    float yz = (q.y + q.y) * q.z, wx = (q.w + q.w) * q.x;
    *out = (Com_Mat4){.elements = {((ww + xx) - yy) - zz, xy + wz, xz - wy, 0, xy - wz,
                                   ((ww - xx) + yy) - zz, yz + wx, 0, xz + wy, yz - wx,
                                   ((ww - xx) - yy) + zz, 0, 0, 0, 0, 1}};
}
static Com_Vec3 cross(Com_Vec3 a, Com_Vec3 b) {
    return (Com_Vec3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static bool normalize(Com_Vec3 *v) {
    float square = v->x * v->x + v->y * v->y + v->z * v->z;
    /* A subnormal square has too few bits to give a unit vector. */
    if (!isfinite(square) || square < FLT_MIN)
        return false;
    float reciprocal = 1.0f / sqrtf(square);
    v->x *= reciprocal;
    v->y *= reciprocal;
    v->z *= reciprocal;
    return true;
}
bool Com_Mat4LookAt(Com_Mat4 *out, Com_Vec3 eye, Com_Vec3 target, Com_Vec3 up) {
    Com_Vec3 forward = {target.x - eye.x, target.y - eye.y, target.z - eye.z};
    if (!normalize(&forward))
        return false;
    Com_Vec3 right = cross(forward, up);
    if (!normalize(&right))
        return false;
    up = cross(right, forward);
    Com_Mat4 result = {.elements = {right.x, up.x, -forward.x, 0, right.y, up.y, -forward.y, 0,
                                    right.z, up.z, -forward.z, 0,
                                    -(right.x * eye.x + right.y * eye.y + right.z * eye.z),
                                    -(up.x * eye.x + up.y * eye.y + up.z * eye.z),
                                    forward.x * eye.x + forward.y * eye.y + forward.z * eye.z, 1}};
    if (!finite_matrix(&result))
        return false;
    *out = result;
    return true;
}
void Com_Mat4RotateY(Com_Mat4 *out, float radians) {
    float sine = sinf(radians), cosine = cosf(radians);
    *out =
        (Com_Mat4){.elements = {cosine, 0, -sine, 0, 0, 1, 0, 0, sine, 0, cosine, 0, 0, 0, 0, 1}};
}
bool Com_Mat4Perspective(Com_Mat4 *out, float fov_y, float aspect, float near_z, float far_z) {
    const bool angled = isfinite(fov_y) && fov_y > 0 && fov_y < 180;
    const bool deep = positive(near_z) && isfinite(far_z) && far_z > near_z;
    if (!angled || !deep || !positive(aspect))
        return false;
    float angle = (fov_y * 0.01745329238474369f) * 0.5f;
    float cotangent = cosf(angle) / sinf(angle);
    float horizontal = cotangent / aspect;
    float offset = (near_z * far_z) / (near_z - far_z);
    /* A field of view, aspect or depth range at the edge of the float range can leave no projection. */
    if (!positive(cotangent) || !positive(horizontal) || !positive(-offset))
        return false;
    *out = (Com_Mat4){.elements = {horizontal, 0, 0, 0, 0, cotangent, 0, 0, 0, 0,
                                   far_z / (near_z - far_z), -1, 0, 0, offset, 0}};
    return true;
}
bool Com_PlaneFromPoints(Com_Plane *out, Com_Vec3 a, Com_Vec3 b, Com_Vec3 c) {
    Com_Vec3 u = {b.x - a.x, b.y - a.y, b.z - a.z}, v = {c.x - b.x, c.y - b.y, c.z - b.z};
    Com_Vec3 n = {v.y * u.z - v.z * u.y, v.z * u.x - v.x * u.z, v.x * u.y - v.y * u.x};
    if (!normalize(&n))
        return false;
    float distance = n.x * a.x + n.y * a.y + n.z * a.z;
    if (!isfinite(distance))
        return false;
    *out = (Com_Plane){.normal = n, .distance = distance};
    return true;
}
void Com_PointBounds(Com_Bounds *out, const Com_Vec3 *points, size_t count) {
    *out = (Com_Bounds){0};
    if (!count)
        return;
    out->min = out->max = points[0];
    for (size_t i = 1; i < count; ++i) {
        out->min.x = fminf(out->min.x, points[i].x);
        out->max.x = fmaxf(out->max.x, points[i].x);
        out->min.y = fminf(out->min.y, points[i].y);
        out->max.y = fmaxf(out->max.y, points[i].y);
        out->min.z = fminf(out->min.z, points[i].z);
        out->max.z = fmaxf(out->max.z, points[i].z);
    }
}
float Com_Acos(float cosine) {
    if (!isfinite(cosine))
        return NAN;
    float scaled = fabsf(cosine) * 1023.0f;
    float angle = 0;
    if (scaled < 1023.0f) {
        size_t index = (size_t)scaled;
        angle = acos_samples[index] +
                (scaled - (float)index) * (acos_samples[index + 1] - acos_samples[index]);
    }
    return cosine < 0 ? 3.1415927410125732f - angle : angle;
}

void Com_Mat4Bounds(Com_Bounds *out, const Com_Mat4 *matrix, const Com_Bounds *bounds) {
    const float low[3] = {bounds->min.x, bounds->min.y, bounds->min.z};
    const float high[3] = {bounds->max.x, bounds->max.y, bounds->max.z};
    const float *m = matrix->elements;
    float minimum[3] = {m[12], m[13], m[14]}, maximum[3] = {m[12], m[13], m[14]};
    for (size_t row = 0; row < 3; ++row) {
        for (size_t column = 0; column < 3; ++column) {
            float a = m[column * 4 + row] * low[column], b = m[column * 4 + row] * high[column];
            if (a < b) {
                minimum[row] += a;
                maximum[row] += b;
            } else {
                minimum[row] += b;
                maximum[row] += a;
            }
        }
    }
    *out = (Com_Bounds){{minimum[0], minimum[1], minimum[2]}, {maximum[0], maximum[1], maximum[2]}};
}
