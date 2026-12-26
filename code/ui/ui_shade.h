/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The veil of the wide character select page, which no archive picture holds, made at load: it covers the glass and
 * the empty squares beside the portrait grid.
 */
#ifndef UI_SHADE_H
#define UI_SHADE_H

#include <stdint.h>

/** The image keys of the two veils, named for the side of the grid each lies on. */
#define UI_SHADE_VEIL_LEFT "shade/veil/left"
#define UI_SHADE_VEIL_RIGHT "shade/veil/right"
/** Both keys above, the shades an asset set holds from its creation. */
#define UI_SHADE_KEYS {UI_SHADE_VEIL_LEFT, UI_SHADE_VEIL_RIGHT}

/**
 * Gives how far the veil covers what lies under it.
 * @param u The way from the grid, 0, to the console, 1. A value outside is held to the nearer end.
 * @return The alpha, 0 at the grid.
 */
float UI_ShadeVeilAlpha(float u);

/**
 * Makes the picture of a shade key.
 * @param key One of the keys above.
 * @param rgba Receives the pixels, 4 bytes a texel with straight alpha, which the caller frees.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for another key or MOTECH_ERR_NOMEM.
 */
int UI_ShadeCompose(const char *key, uint8_t **rgba, uint32_t *width, uint32_t *height);

#endif
