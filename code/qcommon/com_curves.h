/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_curves.h
 * @brief The sRGB curve and the smoothstep. None of them clamps: a caller that needs a range holds its value in it.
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

#endif
