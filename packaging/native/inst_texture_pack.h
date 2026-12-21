/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_TEXTURE_PACK_H
#define INST_TEXTURE_PACK_H
/* The world textures as the installer wrote them (INST_WORLD_TEXTURE_DIR): plain RGBA PNG files and the key index. The
 * game holds a texture as the cartridge's bytes, so a frame and a palette are found by their keys (inst_world.h) and
 * the frame's PNG is read as it is, with the palette's colour mode applied to its colours. No texture format is decoded
 * here. */
#include "packaging/native/inst_world.h"
#include <stddef.h>
#include <stdint.h>

typedef struct InstTexturePack InstTexturePack;

/**
 * Opens the world textures of an extracted folder by reading its key index.
 *
 * @param dir The extracted folder.
 * @return The pack, closed with inst_texture_pack_close, or NULL when the folder holds no index or memory ran out.
 */
InstTexturePack *inst_texture_pack_open(const char *dir);

/**
 * Releases a pack.
 *
 * @param pack The pack, may be NULL.
 */
void inst_texture_pack_close(InstTexturePack *pack);

/* How many frame keys and palette keys a pack holds. */
size_t inst_texture_pack_frames(const InstTexturePack *pack);
size_t inst_texture_pack_palettes(const InstTexturePack *pack);

/**
 * Gives the picture of a texture frame the game holds.
 *
 * @param pack The pack.
 * @param info The texture's first four info bytes (format, a byte, log2 width, log2 height).
 * @param frame The frame's bytes as the game holds them.
 * @param frame_size Their length.
 * @param palette The palette's bytes as the game holds them, after its colour mode, NULL for a format with no palette.
 * @param palette_size Their length.
 * @param out Receives the picture, its rgba freed by the caller.
 * @return 0 on success, -1 when no PNG stands for that frame and palette or the PNG does not read as RGBA.
 */
int inst_texture_pack_image(const InstTexturePack *pack, const uint8_t info[4], const uint8_t *frame, size_t frame_size,
                            const uint8_t *palette, size_t palette_size, InstWorldImage *out);
#endif
