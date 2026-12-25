/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The healing of the menu rock. The archive keeps the stone as a picture with a hole and a patch for the hole, cut
 * to a small palette, so a plain enlargement shows the square of the patch and dotted grain. The healing spreads the step
 * across each edge of the patch, smooths the grain and keeps the fractures, enlarges the stone with a cubic and lifts every
 * channel by the same small step. The lift adds no hue, so the stone keeps the neutral colours of the cartridge.
 */
#ifndef UI_MENU_ROCK_H
#define UI_MENU_ROCK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The step of 255 each channel of the stone is lifted by. */
enum { MENU_ROCK_LIFT = 8 };

/** How many times larger the healed stone is on each side, and the longest side of a stone that is still enlarged. */
enum { MENU_ROCK_ZOOM = 4, MENU_ROCK_ZOOM_SIDE_MAX = 512 };

/** The box of the patch in the texels of the stone, right and bottom exclusive. */
typedef struct MenuRockPatch {
    int x0, y0, x1, y1;
} MenuRockPatch;

/**
 * Spreads the step across each edge the patch has inside the stone over the texels on both sides of the edge. The step is
 * the difference of the stone and the patch averaged along the edge, so a fracture that crosses the edge stays.
 * @param rgba The stone with the patch in it, 4 bytes a texel.
 * @param width The width of the stone.
 * @param height The height of the stone.
 * @param patch The box of the patch, inside the stone.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no stone or a patch outside it, or MOTECH_ERR_NOMEM.
 */
int menu_rock_seam(uint8_t *rgba, int width, int height, MenuRockPatch patch);

/**
 * Smooths the grain and keeps the fractures: each texel becomes the mean of itself and its eight neighbours, each weighted
 * by how near it is in place and in brightness. The alpha is left alone.
 * @param rgba The stone, 4 bytes a texel.
 * @param width The width of the stone.
 * @param height The height of the stone.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no stone, or MOTECH_ERR_NOMEM.
 */
int menu_rock_smooth(uint8_t *rgba, int width, int height);

/**
 * Lifts red, green and blue by MENU_ROCK_LIFT and stops at white. The alpha is left alone.
 * @param rgba The pixels, 4 bytes each.
 * @param texels The number of texels.
 */
void menu_rock_lift(uint8_t *rgba, size_t texels);

/**
 * Tells how many times larger a stone is drawn into its healed picture.
 * @param width The width of the stone.
 * @param height The height of the stone.
 * @return MENU_ROCK_ZOOM, or 1 for a stone with a side above MENU_ROCK_ZOOM_SIDE_MAX.
 */
int menu_rock_zoom(int width, int height);

/**
 * Enlarges a picture by a whole number with a cubic through its texels. The result is opaque.
 * @param rgba The picture, 4 bytes a texel.
 * @param width Its width.
 * @param height Its height.
 * @param zoom How many times larger each side gets, 1 to MENU_ROCK_ZOOM.
 * @return A malloc'd picture of width times zoom by height times zoom the caller frees, or nullptr for a bad argument or no
 *         memory.
 */
uint8_t *menu_rock_enlarge(const uint8_t *rgba, int width, int height, int zoom);

#ifdef __cplusplus
}
#endif

#endif
