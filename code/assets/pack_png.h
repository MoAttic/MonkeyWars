/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_PNG_H
#define UI_PNG_H

#include <stddef.h>
#include <stdint.h>

#include "motech/status.h"

/**
 * @module PNG decoding for menu skins and the font atlas. The assets are PNG files read through the VFS.
 */

/**
 * A decoded picture.
 * @behavior Owns width * height * 4 bytes of RGBA8, top row first, straight alpha.
 * @invariant rgba is nullptr exactly when the pixmap is empty.
 */
typedef struct UI_Pixmap {
    uint32_t width;
    uint32_t height;
    uint8_t *rgba;
} UI_Pixmap;

/**
 * Decodes a PNG.
 * @behavior Reads 8 bit gray, gray alpha, RGB, RGBA and palette images that are not interlaced, and writes RGBA8.
 * @invariant On failure the pixmap is empty. A truncated or corrupt file is MOTECH_ERR_FORMAT, an interlaced or 16 bit
 *            file is MOTECH_ERR_UNSUPPORTED, a missing argument is MOTECH_ERR_INVALID.
 */
int UI_PngDecode(const void *data, size_t size, UI_Pixmap *out);

/**
 * Releases a pixmap.
 * @behavior Frees the pixels and empties the pixmap.
 * @invariant Safe on an empty pixmap.
 */
void UI_PixmapFree(UI_Pixmap *pixmap);

#endif
