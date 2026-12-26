/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Pack PNG image and world texture loader over MoTech VFS.
 */
#ifndef PACK_TEXTURE_H
#define PACK_TEXTURE_H

#include <stdint.h>

#include "motech/pack.h"
#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Decoded RGBA8 image loaded from a pack PNG asset.
 */
typedef struct Pack_Image {
    uint32_t width;
    uint32_t height;
    uint8_t *rgba;
} Pack_Image;

/**
 * Reads and decodes one PNG image from the mounted MoTech VFS.
 * @param vfs Mounted MoTech virtual file system.
 * @param path Pack-relative path such as images/ui/button.png.
 * @param out Destination Pack_Image receiving allocated RGBA8 pixels.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a missing file (reported on stderr), MOTECH_ERR_INVALID for a bad
 * argument, MOTECH_ERR_FORMAT or MOTECH_ERR_UNSUPPORTED for a file that is no readable PNG, or MOTECH_ERR_NOMEM.
 */
int Pack_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out);

/**
 * Loads one imported world texture by frame key and palette key.
 * @param vfs Mounted MoTech virtual file system.
 * @param frame_key Frame image key from the pack index.
 * @param palette_key Palette key (0 for direct-color images).
 * @param out Destination Pack_Image receiving allocated RGBA8 pixels.
 * @return The status of Pack_ImageLoad for images/world/<frame key>_<palette key>.png, both keys as 16 lowercase hex
 * digits.
 */
int Pack_TextureLoad(MoTechVfs *vfs, uint64_t frame_key, uint64_t palette_key, Pack_Image *out);

/**
 * Loads the normal map beside an imported world texture: <image>_normal.png next to <image>.png. It holds a tangent space
 * normal in linear RGB with green up the image, and 128, 128, 255 is flat. A map is optional, so a missing one is no error
 * and is not reported.
 * @param vfs Mounted MoTech virtual file system.
 * @param image Pack path of the texture the map belongs to.
 * @param out Destination Pack_Image receiving allocated RGBA8 pixels.
 * @return MOTECH_ERR_NOT_FOUND for an image with no map or outside textures/world, else the status of Pack_ImageLoad.
 */
int Pack_NormalLoad(MoTechVfs *vfs, const char *image, Pack_Image *out);

/**
 * Releases pixel memory owned by a Pack_Image and zeros the struct.
 * @param image Image to release.
 */
void Pack_ImageFree(Pack_Image *image);

#ifdef __cplusplus
}
#endif

#endif
