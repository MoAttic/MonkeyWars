/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one PNG decoder of the pack. Menu skins, the font atlas, world textures and model images are PNG files
 * read through the VFS and decoded here.
 */
#ifndef PACK_PNG_H
#define PACK_PNG_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_texture.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Decodes a PNG file held in memory.
 * @behavior Reads 8 bit gray, gray alpha, RGB, RGBA and palette images and 4 bit gray and palette images that are not
 *           interlaced, and writes RGBA8 with the top row first and straight alpha. The caller releases the pixels with
 *           Pack_ImageFree.
 * @invariant On failure the image is empty. A truncated or corrupt file is MOTECH_ERR_FORMAT, an interlaced file
 *            or one of another depth is MOTECH_ERR_UNSUPPORTED, a missing argument is MOTECH_ERR_INVALID.
 * @param data The PNG file bytes.
 * @param size The PNG file length.
 * @param out Receives the decoded image.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
int Pack_PngDecode(const void *data, size_t size, Pack_Image *out);

#ifdef __cplusplus
}
#endif

#endif
