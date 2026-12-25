#ifndef ANIM_COLLISION_TRACE_H
#define ANIM_COLLISION_TRACE_H
#include "TYPES.H"
#include "ANIM/RAY180.H"

extern void PolyCol_TraceMeshTriangle(ContextB0 *, CollisionVertex **);

/* Clip bits compare IEEE-754 bit patterns: for non-negative floats the integer order is the float
 * order, so `limit - |value|` goes negative exactly when |value| exceeds the limit. */

/* Two bits per axis: bit `shift` when value > limit, bit `shift + 1` when value < -limit. */
static inline u32 Clip_AxisOutside(f32 *value, f32 *limit, s32 shift) {
    u32 coordinate = *(u32 *)value;
    return ((*(u32 *)limit - (coordinate & 0x7FFFFFFFU)) >> 31U) << ((u32)shift + (coordinate >> 31U));
}

/* 1 when value is non-negative and beyond limit. */
static inline u32 Clip_BeyondPositive(f32 *value, f32 *limit) {
    u32 coordinate = *(u32 *)value;
    return ~(coordinate >> 31U) & ((*(u32 *)limit - coordinate) >> 31U);
}

/* 1 when value is negative and beyond -limit. */
static inline u32 Clip_BeyondNegative(f32 *value, f32 *limit) {
    u32 coordinate = *(u32 *)value;
    return (coordinate >> 31U) & ((*(u32 *)limit - (coordinate & 0x7FFFFFFFU)) >> 31U);
}
#endif
