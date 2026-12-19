/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_WORLD_H
#define INST_WORLD_H
/* The world slice's texture and sprite resources, read as the game does. The slice opens with a table of root groups.
 * Group 3 holds the textures and group 16 the tiled sprites, each entry an RNC stream or plain bytes. A texture
 * resource unpacks to a pack of three sections: the info bytes (format, a byte, log2 width, log2 height), a pack of
 * frames, and a pack of palettes. */
#include <stddef.h>
#include <stdint.h>

enum {
    INST_WORLD_GROUP_TEXTURES = 3,
    INST_WORLD_GROUP_SPRITES = 16,
    INST_WORLD_FORMATS = 8
};

typedef struct {
    size_t textures;                /* entries of group 3 */
    size_t textures_empty;          /* entries with no bytes */
    size_t textures_read;           /* entries that unpacked and parsed */
    size_t formats[INST_WORLD_FORMATS]; /* textures read, by format byte */
    size_t frames, palettes;        /* summed over the textures read */
    size_t sprites;                 /* entries of group 16 */
    size_t sprites_read;            /* entries that unpacked and decoded to pixels */
    size_t sprite_frames;           /* summed over the sprites read */
} InstWorldAudit;

/**
 * Walks the textures and sprites of a world slice and counts what reads cleanly.
 *
 * @param world The slice's bytes, big endian, as the cartridge holds them.
 * @param size The slice's length.
 * @param audit Receives the counts.
 * @return 0 when the slice has both groups, -1 for a slice that does not hold the root table.
 */
int inst_world_audit(const uint8_t *world, size_t size, InstWorldAudit *audit);

typedef struct {
    unsigned format;                /* the info byte 0: 0 CI8, 1 CI4, 2 RGBA32, 3 CI4 with IA16 colours, 4 RGBA16, 5 I8 */
    unsigned width, height;         /* pixels, from the log2 bytes of the info */
    size_t frames, palettes;
    size_t frame_bytes;             /* the first frame's length */
} InstWorldTexture;

/**
 * Reads the shape of one unpacked texture resource.
 *
 * @param block The unpacked bytes.
 * @param size Their length.
 * @param texture Receives the shape.
 * @return 0 on success, -1 when the resource is not three sections of the kinds above.
 */
int inst_world_texture_shape(const uint8_t *block, size_t size, InstWorldTexture *texture);
#endif
