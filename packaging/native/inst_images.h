/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_IMAGES_H
#define INST_IMAGES_H
/**
 * @module World texture export: every frame of the world slice's texture group in every palette and colour mode as one
 * RGBA PNG named by its keys, plus the key index.
 *
 * Files are images/world/<frame key>_<palette key>.png with 16 lowercase hex digits each. A texture with no palette
 * uses palette key 0000000000000000. The index is images/world/index.txt in the "f" and "p" line formats of
 * inst_world.h.
 */
#include <stddef.h>
#include <stdint.h>

#define INST_IMAGES_DIR "images/world"
#define INST_IMAGES_INDEX "index.txt"
#define INST_IMAGES_NAME "%016llx_%016llx.png"

/**
 * Writes one new file. The callback refuses an existing path.
 *
 * @param path The file path.
 * @param bytes The content.
 * @param size Its length.
 * @return 0 on success, -1 with errno set.
 */
typedef int (*InstWriteFile)(const char *path, const uint8_t *bytes, size_t size);

/**
 * Builds the file name of one world image.
 *
 * @param out Receives the name relative to the images/world folder.
 * @param capacity Room in out.
 * @param frame_key The frame key.
 * @param palette_key The palette key, 0 for a texture with no palette.
 * @return 0 on success, -1 when the name does not fit.
 */
int inst_images_name(char *out, size_t capacity, uint64_t frame_key, uint64_t palette_key);

/**
 * Exports the texture group of a world slice below stage/images/world.
 *
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of PNG files written, may be NULL.
 * @return 0 on success, -1 with errno set. A slice with no texture group is EILSEQ: nothing is skipped quietly.
 */
int inst_images_export(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written);
#endif
