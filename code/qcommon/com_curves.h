/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_curves.h
 * @brief The sRGB curve, the smoothstep and the math of texel loops. None of them clamps: a caller that needs a range holds its value in it.
 */
#ifndef COM_CURVES_H
#define COM_CURVES_H
#include <math.h>

/**
 * Gives a screen colour channel as linear light.
 * @param screen Channel as the screen shows it, 0 to 1.
 * @return The linear light.
 */
static inline float Com_SrgbToLinear(float screen) {
    return screen <= 0.04045f ? screen / 12.92f : powf((screen + 0.055f) / 1.055f, 2.4f);
}

/**
 * Gives linear light as a screen colour channel.
 * @param light Linear light, 0 to 1.
 * @return The channel as the screen shows it.
 */
static inline float Com_LinearToSrgb(float light) {
    return light <= 0.0031308f ? 12.92f * light : 1.055f * powf(light, 1.0f / 2.4f) - 0.055f;
}

/**
 * Eases a share so it leaves 0 and reaches 1 with no step in its speed.
 * @param share 0 to 1.
 * @return The eased share.
 */
static inline float Com_Smoothstep(float share) { return share * share * (3.0f - 2.0f * share); }

/**
 * Gives the length of a diagonal as hypotf does for finite sides, bit for bit, with no call into libm, for loops over every
 * texel of a picture.
 * @param x One side.
 * @param y The other side.
 * @return The length.
 */
static inline float Com_Diagonal(float x, float y) { return (float)sqrt((double)x * (double)x + (double)y * (double)y); }

/**
 * Gives the nearest whole number as lroundf does, halves up, for a value of 0 or more that fits an int, with no call into libm.
 * @param value 0 or more.
 * @return The rounded value.
 */
static inline int Com_RoundPositive(float value) {
    const int whole = (int)value;
    return whole + (value - (float)whole >= 0.5f);
}

#endif
