/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_texture.c
 * @brief Reads PNG images and imported world textures out of the MoTech VFS. A mod layer overrides a base file
 *        because the VFS resolves the top layer first.
 */
#include "assets/pack_texture.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_png.h"

/** The most bytes of one PNG file the loader takes in. */
enum { PACK_PNG_LIMIT = 256 * 1024 * 1024 };

/**
 * Reports a missing pack file on stderr, the host log of the loader.
 * @param path The pack path that did not resolve.
 */
static void report_missing(const char *path)
{
    (void)fprintf(stderr, "pack: %s is not in the pack\n", path);
}

/**
 * Reads and decodes one PNG image.
 * @param vfs The mounted pack.
 * @param path The pack path.
 * @param optional True for a file that may be missing, which is then not reported.
 * @param out Receives the pixels, empty on entry.
 * @return MOTECH_OK or why the image could not be read.
 */
static int image_read(MoTechVfs *vfs, const char *path, bool optional, Pack_Image *out)
{
    void *bytes = nullptr;
    size_t size = 0;
    const int read = motech_vfs_read(vfs, path, &bytes, &size);
    if (read == MOTECH_ERR_NOT_FOUND && !optional) report_missing(path);
    if (read != MOTECH_OK) return read;
    const int status = size > PACK_PNG_LIMIT ? MOTECH_ERR_FORMAT : Pack_PngDecode(bytes, size, out);
    motech_vfs_free(bytes);
    if (status != MOTECH_OK) (void)fprintf(stderr,"pack: %s is not a readable PNG (%s)\n", path, motech_status_name(status));
    return status;
}

int Pack_ImageLoad(MoTechVfs *vfs, const char *path, Pack_Image *out)
{
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Image){0};
    return vfs && path ? image_read(vfs, path, false, out) : MOTECH_ERR_INVALID;
}

int Pack_TextureLoad(MoTechVfs *vfs, uint64_t frame_key, uint64_t palette_key, Pack_Image *out)
{
    char path[64];
    const int length = snprintf(path, sizeof path, "textures/world/%016" PRIx64 "_%016" PRIx64 ".png", frame_key,
                                palette_key);
    if (length < 0 || (size_t)length >= sizeof path) return MOTECH_ERR_INVALID;
    return Pack_ImageLoad(vfs, path, out);
}

int Pack_NormalLoad(MoTechVfs *vfs, const char *image, Pack_Image *out)
{
    static const char folder[] = "textures/world/", ending[] = ".png";
    if (!out) return MOTECH_ERR_INVALID;
    *out = (Pack_Image){0};
    if (!vfs || !image) return MOTECH_ERR_INVALID;
    const size_t length = strlen(image), tail = sizeof ending - 1;
    if (length <= sizeof folder - 1 + tail || strncmp(image, folder, sizeof folder - 1) != 0 ||
        strcmp(image + length - tail, ending) != 0)
        return MOTECH_ERR_NOT_FOUND;
    char path[160];
    const int written = snprintf(path, sizeof path, "%.*s_normal.png", (int)(length - tail), image);
    if (written < 0 || (size_t)written >= sizeof path) return MOTECH_ERR_INVALID;
    return image_read(vfs, path, true, out);
}

void Pack_ImageFree(Pack_Image *image)
{
    if (!image) return;
    free(image->rgba);
    *image = (Pack_Image){0};
}
