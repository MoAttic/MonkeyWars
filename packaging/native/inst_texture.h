/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_TEXTURE_H
#define INST_TEXTURE_H
/* One cartridge texture as an editable PNG and back, byte for byte. The cartridge holds the pixels row after row, 4, 8,
 * 16 or 32 bits each, every row padded to a multiple of 8 bytes (the texture memory's row width), and for 4 and 8 bits
 * optionally a palette of 16 bit 5551 colours. The PNG is width by height with the padding stripped. Padding bytes that
 * are not zero ride along in a private ancillary chunk, so the cartridge's bytes come back whatever they were.
 *   no palette, 4 or 8 bits  gray PNG, the sample is the pixel
 *   palette, 4 or 8 bits     indexed PNG, the sample is the index, PLTE and tRNS hold the colours
 *   16 bits                  RGBA PNG, 5551 widened to 8 bits a channel and narrowed again on the way back
 *   32 bits                  RGBA PNG, the bytes as they are
 * Whether a texture converts depends on its table record alone, so the extractor and the reader agree on it. */
#include "packaging/native/inst_png.h"
#include <stdbool.h>

/**
 * Tells whether a texture can be held as a PNG and read back exactly.
 *
 * @param bits Bits in one pixel: 4, 8, 16 or 32.
 * @param width Pixels in a row, 1 to INST_PNG_MAX_SIDE.
 * @param height Rows, 1 to INST_PNG_MAX_SIDE.
 * @param colors Palette entries, 0 for none. At most 1 << bits, and 0 for 16 and 32 bits.
 * @return True when the texture converts.
 */
bool inst_texture_convertible(unsigned bits, unsigned width, unsigned height, unsigned colors);

/**
 * Gives the bytes in one cartridge row of a texture, padded to a multiple of 8.
 * That is (width + 7) & ~7 pixels at 8 bits, (width + 15) & ~15 at 4, (width + 3) & ~3 at 16 and (width + 1) & ~1 at 32.
 *
 * @param bits Bits in one pixel.
 * @param width Pixels in a row.
 * @return The bytes in a row.
 */
size_t inst_texture_row_bytes(unsigned bits, unsigned width);

/**
 * Gives the bytes of a texture's pixels as the cartridge holds them, padding included.
 *
 * @param bits Bits in one pixel.
 * @param width Pixels in a row.
 * @param height Rows.
 * @return The byte count.
 */
size_t inst_texture_pixel_bytes(unsigned bits, unsigned width, unsigned height);

/**
 * Encodes a texture as a PNG file.
 *
 * @param bits Bits in one pixel.
 * @param width Pixels in a row.
 * @param height Rows.
 * @param colors Palette entries, 0 for none.
 * @param pixels The cartridge's pixel bytes.
 * @param palette The cartridge's palette, colors big endian 16 bit entries, NULL when colors is 0.
 * @param png Receives a malloc'd file, freed by the caller.
 * @param size Receives the file's length.
 * @return 0 on success, -1 for a texture that does not convert or when memory is gone.
 */
int inst_texture_encode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *pixels,
                        const uint8_t *palette, uint8_t **png, size_t *size);

/**
 * Decodes a PNG file back into the cartridge's bytes.
 *
 * @param bits Bits in one pixel.
 * @param width Pixels in a row.
 * @param height Rows.
 * @param colors Palette entries, 0 for none.
 * @param png The file.
 * @param size The file's length.
 * @param pixels Receives inst_texture_pixel_bytes bytes.
 * @param palette Receives colors * 2 bytes, NULL when colors is 0.
 * @return 0 on success, -1 when the file is damaged or does not match the texture's shape.
 */
int inst_texture_decode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *png,
                        size_t size, uint8_t *pixels, uint8_t *palette);
#endif
