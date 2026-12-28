/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Vertex normals from the faces of a triangle list. */
#ifndef R_NORMALS_H
#define R_NORMALS_H

#include <math.h>
#include <stddef.h>

static inline void R_Cross(const float u[3], const float v[3], float out[3]) {
    out[0] = u[1] * v[2] - u[2] * v[1];
    out[1] = u[2] * v[0] - u[0] * v[2];
    out[2] = u[0] * v[1] - u[1] * v[0];
}

/* The cross product of two edges of a face. Its length is twice the area, so a bigger face weighs more in a sum. */
static inline void R_FaceCross(const float a[3], const float b[3], const float c[3], float out[3]) {
    const float u[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    const float v[3] = {c[0] - a[0], c[1] - a[1], c[2] - a[2]};
    R_Cross(u, v, out);
}

/* Makes summed face normals unit length. A vertex that no face reaches takes +Z. */
static inline void R_NormalsFinish(float (*normals)[3], size_t count) {
    for (size_t i = 0; i < count; ++i) {
        float *n = normals[i];
        const float length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        const bool faces = isfinite(length) && length > 1e-12f;
        for (int axis = 0; axis < 3; ++axis)
            n[axis] = faces ? n[axis] / length : (float)(axis == 2);
    }
}

#endif
