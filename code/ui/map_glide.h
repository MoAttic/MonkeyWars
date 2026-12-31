/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_MAP_GLIDE_H
#define UI_MAP_GLIDE_H
/* A number that glides towards where it is aimed, as the camera of a map does.
 *
 * Pure C: nothing reads a clock or a screen. */
#include <math.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Where the number is and where it glides to. */
typedef struct MapGlide {
    float at, aim;
} MapGlide;

/**
 * Moves a number on by a time.
 * @param glide The number.
 * @param seconds The time.
 * @return True when it moved.
 */
static inline bool MapGlide_Step(MapGlide *glide, double seconds) {
    /* the part of the way left that goes in a second, as a rate, and how near to its aim it stands */
    static constexpr float RATE = 5.2306f, STANDS = 0.004f;
    if (glide->at == glide->aim) {
        return false;
    }
    glide->at += (glide->aim - glide->at) * (1.0f - expf(-RATE * (float)seconds));
    if (fabsf(glide->aim - glide->at) < STANDS) {
        glide->at = glide->aim;
    }
    return true;
}

#ifdef __cplusplus
}
#endif

#endif
