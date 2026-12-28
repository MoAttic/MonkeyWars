/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_LIGHT_IMAGE_H
#define INST_LIGHT_IMAGE_H
/**
 * @module Writes the light images as small PNG files. inst_png.h stores its rows as they are, which would make the light pack more than
 * twice as large.
 */
#include <stddef.h>
#include <stdint.h>

/**
 * Encodes an image of 8 bits a channel. Each row is filtered in the way that leaves the least, and then compressed.
 * @param width Pixels in a row.
 * @param height Rows.
 * @param channels 1 for grey, 3 for red, green and blue, or 4 with alpha.
 * @param pixels The rows from the top.
 * @param size Receives the length of the file.
 * @return The file, freed by the caller, or nullptr when memory is gone or the size is out of range.
 */
uint8_t *inst_light_image_write(uint32_t width, uint32_t height, size_t channels, const uint8_t *pixels, size_t *size);
#endif
