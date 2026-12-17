/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_MATH_H
#define COM_MATH_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {
    float x, y, z;
} Com_Vec3;
typedef struct {
    float x, y, z, w;
} Com_Quat;
/* Column-major matrices, column vectors, translation in elements 12..14. */
typedef struct {
    float elements[16];
} Com_Mat4;
typedef struct {
    Com_Vec3 normal;
    float distance;
} Com_Plane;
typedef struct {
    Com_Vec3 min, max;
} Com_Bounds;
typedef struct {
    uint32_t state;
} Com_Random;
void Com_Mat4Identity(Com_Mat4 *out);
void Com_Mat4Multiply(Com_Mat4 *out, const Com_Mat4 *left, const Com_Mat4 *right);
bool Com_Mat4InverseAffine(Com_Mat4 *out, const Com_Mat4 *matrix);
Com_Vec3 Com_Mat4Point(const Com_Mat4 *matrix, Com_Vec3 point);
Com_Quat Com_QuatMultiply(Com_Quat left, Com_Quat right);
void Com_QuatMatrix(Com_Mat4 *out, Com_Quat quaternion);
bool Com_Mat4LookAt(Com_Mat4 *out, Com_Vec3 eye, Com_Vec3 target, Com_Vec3 up);
void Com_Mat4RotateY(Com_Mat4 *out, float radians);
/* Right-handed perspective with native depth 0..1; fov_y is in degrees. */
bool Com_Mat4Perspective(Com_Mat4 *out, float fov_y, float aspect, float near_z, float far_z);
bool Com_PlaneFromPoints(Com_Plane *out, Com_Vec3 first, Com_Vec3 second, Com_Vec3 third);
void Com_Mat4Bounds(Com_Bounds *out, const Com_Mat4 *matrix, const Com_Bounds *bounds);
void Com_PointBounds(Com_Bounds *out, const Com_Vec3 *points, size_t count);
/* Linear interpolation of 1024 float-rounded acos samples on [0,1]. */
float Com_Acos(float cosine);
uint32_t Com_RandomNext(Com_Random *random);
/* Independent library stream, originally initialized to one. */
uint32_t Com_LibraryRandomNext(Com_Random *random);
float Com_RandomRange(Com_Random *random, float first, float second);
#endif
