/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_PNG_H
#define INST_PNG_H
/* A small PNG reader and writer for the extracted textures: non interlaced images of gray 4 or 8 bits, RGB 8 bits,
 * indexed 4 or 8 bits (with PLTE and tRNS) and RGBA 8 bits. The reader inflates any zlib stream, checks every CRC and
 * the Adler checksum and undoes all five filters. The writer stores its rows unfiltered in uncompressed deflate blocks,
 * which every PNG reader understands. No other module is needed. */
#include <stddef.h>
#include <stdint.h>

enum {
    INST_PNG_GRAY = 0,
    INST_PNG_RGB = 2,
    INST_PNG_INDEXED = 3,
    INST_PNG_RGBA = 6,
    INST_PNG_MAX_SIDE = 4096
};

typedef struct {
    uint32_t width, height;
    uint8_t depth, type; /* the IHDR bit depth and colour type */
    uint8_t *rows;       /* height rows of stride bytes, unfiltered, pixels packed high bits first */
    size_t stride;
    uint8_t palette[768]; /* red, green, blue of each entry */
    size_t palette_count;
    uint8_t alpha[256]; /* tRNS alpha of the first alpha_count entries, the others are opaque */
    size_t alpha_count;
    uint8_t *extra; /* the private chunk rwPd: bytes the picture does not show, NULL when there is none */
    size_t extra_size;
} InstPng;

enum { INST_PNG_MAX_EXTRA = 16777216 };

/**
 * Gives the bytes in one row of an image.
 *
 * @param width Pixels in a row.
 * @param depth Bits in one sample.
 * @param type The PNG colour type.
 * @return Bytes in a row, 0 for a depth and colour type this module does not handle.
 */
size_t inst_png_stride(uint32_t width, unsigned depth, unsigned type);

/**
 * Encodes an image as a PNG file. Extra bytes go in an ancillary private chunk, which other programs skip.
 *
 * @param png The image, its rows laid out for its depth and type.
 * @param out Receives a malloc'd file, freed by the caller.
 * @param size Receives the file's length.
 * @return 0 on success, -1 for an image that does not fit its fields or when memory is gone.
 */
int inst_png_write(const InstPng *png, uint8_t **out, size_t *size);

/**
 * Decodes a PNG file.
 *
 * @param bytes The file.
 * @param size The file's length.
 * @param png Receives the image, released with inst_png_free. Zeroed when the file is refused.
 * @return 0 on success, -1 for a file that is damaged, truncated, interlaced or of a kind this module does not read.
 */
int inst_png_read(const uint8_t *bytes, size_t size, InstPng *png);

/**
 * Releases a decoded image.
 *
 * @param png The image, may be NULL.
 */
void inst_png_free(InstPng *png);
#endif
