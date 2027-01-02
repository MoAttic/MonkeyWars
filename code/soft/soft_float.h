/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arithmetic on 16 pixels at once, with the names of the shading language where it has one.
 */
#ifndef SOFT_FLOAT_H
#define SOFT_FLOAT_H

#include "soft/soft_lanes.h"

SOFT_INLINED Floats pick(Words where, Floats yes, Floats no) {
    return (Floats)(((Words)yes & where) | ((Words)no & ~where));
}

SOFT_INLINED Floats all_of(float value) {
    return (Floats){0} + value;
}

SOFT_INLINED Floats least(Floats a, Floats b) {
    return pick((Words)(a < b), a, b);
}

SOFT_INLINED Floats most(Floats a, Floats b) {
    return pick((Words)(a > b), a, b);
}

/** Holds lanes from 0 to 1. A lane without a number becomes 0. */
SOFT_INLINED Floats hold(Floats a) {
    return least(most(a, all_of(0.0f)), all_of(1.0f));
}

SOFT_INLINED Floats mix(Floats a, Floats b, Floats share) {
    return a + (b - a) * share;
}

SOFT_INLINED Floats absolute(Floats a) {
    return (Floats)((Words)a & (uint32_t)INT32_MAX);
}

SOFT_INLINED Floats floor_of(Floats a) {
    return __builtin_elementwise_floor(a);
}

SOFT_INLINED Signs whole(Floats a) {
    return __builtin_convertvector(a, Signs);
}

/** The smooth step of the shading language between two edges. */
SOFT_INLINED Floats smooth_step(Floats low, Floats high, Floats a) {
    const Floats t = hold((a - low) / (high - low));
    return t * t * (3.0f - 2.0f * t);
}

/** True when a mask has a bit in any lane. */
SOFT_INLINED bool any_of(Words where) {
    return __builtin_reduce_or(where) != 0;
}

SOFT_INLINED Floats root_of(Floats a) {
    return __builtin_elementwise_sqrt(a);
}

/** Two to the power of a, for an answer that is a normal number. Wrong by less than a part in
 * 300000. */
SOFT_INLINED Floats power_of_two(Floats a) {
    enum { FRACTION_BITS = 23, NO_EXPONENT = 127 };
    const Floats held = least(most(a, all_of(-125.0f)), all_of(125.0f));
    const Floats steps = floor_of(held + 0.5f);
    const Floats y = (held - steps) * 0.693147181f;
    const Floats part =
        1.0f +
        y * (1.0f + y * (0.5f + y * (1.0f / 6.0f + y * (1.0f / 24.0f + y * (1.0f / 120.0f)))));
    return part * (Floats)((whole(steps) + NO_EXPONENT) << FRACTION_BITS);
}

/** The power of two that gives a, which is above zero. */
SOFT_INLINED Floats exponent_of(Floats a) {
    enum { FRACTION_BITS = 23 };
    /* The bits of the root of one half. They bring the rest of a number into 0.71 to 1.41. */
    static constexpr int32_t LOW_BITS = 0x3F3504F3;
    const Signs bits = (Signs)a - LOW_BITS;
    const Signs steps = bits >> FRACTION_BITS;
    const Floats part = (Floats)((Signs)a - (Signs)((Words)steps << FRACTION_BITS));
    const Floats t = (part - 1.0f) / (part + 1.0f);
    const Floats square = t * t;
    const Floats log =
        t *
        (2.88539008f + square * (0.961796694f + square * (0.577078016f + square * 0.412198583f)));
    return __builtin_convertvector(steps, Floats) + log;
}

/** A number above zero to a power. */
SOFT_INLINED Floats power_of(Floats a, float power) {
    return power_of_two(exponent_of(a) * power);
}

/** A place, a way or the light of three channels for every lane. */
typedef struct Lanes3 {
    Floats x, y, z;
} Lanes3;

SOFT_INLINED Lanes3 lanes3(const float a[3]) {
    return (Lanes3){all_of(a[0]), all_of(a[1]), all_of(a[2])};
}

SOFT_INLINED Lanes3 gray3(Floats a) {
    return (Lanes3){a, a, a};
}

SOFT_INLINED Lanes3 add3(Lanes3 a, Lanes3 b) {
    return (Lanes3){a.x + b.x, a.y + b.y, a.z + b.z};
}

SOFT_INLINED Lanes3 less3(Lanes3 a, Lanes3 b) {
    return (Lanes3){a.x - b.x, a.y - b.y, a.z - b.z};
}

SOFT_INLINED Lanes3 by3(Lanes3 a, Lanes3 b) {
    return (Lanes3){a.x * b.x, a.y * b.y, a.z * b.z};
}

SOFT_INLINED Lanes3 scale3(Lanes3 a, Floats by) {
    return (Lanes3){a.x * by, a.y * by, a.z * by};
}

SOFT_INLINED Lanes3 pick3(Words where, Lanes3 yes, Lanes3 no) {
    return (Lanes3){pick(where, yes.x, no.x), pick(where, yes.y, no.y), pick(where, yes.z, no.z)};
}

SOFT_INLINED Lanes3 mix3(Lanes3 a, Lanes3 b, Floats share) {
    return (Lanes3){mix(a.x, b.x, share), mix(a.y, b.y, share), mix(a.z, b.z, share)};
}

SOFT_INLINED Floats dot3(Lanes3 a, Lanes3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

SOFT_INLINED Lanes3 cross3(Lanes3 a, Lanes3 b) {
    return (Lanes3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

/** The largest of three channels. */
SOFT_INLINED Floats peak3(Lanes3 a) {
    return most(a.x, most(a.y, a.z));
}

#endif
