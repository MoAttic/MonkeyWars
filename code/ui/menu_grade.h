/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The colour grade of the menu rock and the soft shadow along the window edges. The cartridge's menu art reads
 * faded, so every rock colour takes the same grade: saturation 1.30, contrast 1.12 around mid value, and a lift of 0.02.
 * Greys keep their place and black stays black under saturation. The edge shadow darkens only near the window's own
 * edges, within a band of the shorter side, so it is equally wide on all four edges at every aspect.
 */
#ifndef UI_MENU_GRADE_H
#define UI_MENU_GRADE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The grade in thousandths: saturation and contrast multiply, the lift is added to the value after contrast. */
enum { MENU_GRADE_SATURATION = 1300, MENU_GRADE_CONTRAST = 1120, MENU_GRADE_LIFT = 20 };

/** The edge shadow: the darkest it gets at a corner out of 100, and the band as hundredths of the shorter side. */
enum { MENU_SHADOW_STRENGTH = 16, MENU_SHADOW_BAND = 34 };

/**
 * Grades one colour.
 * @param rgb Red, green and blue, graded in place.
 */
void menu_grade_rgb(uint8_t rgb[3]);

/**
 * Grades every opaque or translucent texel of an RGBA picture. The alpha is left alone.
 * @param rgba The pixels, 4 bytes each.
 * @param texels The number of texels.
 */
void menu_grade_image(uint8_t *rgba, size_t texels);

/**
 * Gives how much of its light a window position keeps under the edge shadow.
 * @param x Position across, 0 to width.
 * @param y Position down, 0 to height.
 * @param width Window width in pixels.
 * @param height Window height in pixels.
 * @return The light kept, 1 in the middle and no less than 1 minus the strength at a corner.
 */
float menu_shadow_light(float x, float y, float width, float height);

/** Texels from each edge of the shadow picture that carry the falloff: the picture is two of these plus a clear core. */
enum { MENU_SHADOW_EDGE = 32, MENU_SHADOW_CORE = 2 };

/**
 * Fills the picture a nine slice stretches into the edge shadow: black with the shadow's opacity as alpha. Each corner
 * holds the falloff of both axes, each edge strip the falloff of its own axis, the core is clear.
 * @param rgba Receives (2 * MENU_SHADOW_EDGE + MENU_SHADOW_CORE) squared texels, 4 bytes each.
 */
void menu_shadow_image(uint8_t *rgba);

#ifdef __cplusplus
}
#endif

#endif
