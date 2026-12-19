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
    size_t rebuilt_exact;           /* textures read whose block the plain pack writer reproduces byte for byte */
    size_t rebuilt_other;           /* textures read that it does not */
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
 * Writes a pack of sections: the count, count + 1 offsets counted from the first word, then the sections one after the
 * other with nothing between them.
 *
 * @param sections The sections.
 * @param sizes Their lengths.
 * @param count How many.
 * @param out Receives the pack, at least 4 * (count + 2) + the sections' lengths bytes.
 * @return The pack's length.
 */
size_t inst_world_pack_write(const uint8_t *const *sections, const size_t *sizes, size_t count, uint8_t *out);

/**
 * Rebuilds an unpacked texture resource from its own sections with inst_world_pack_write and says whether the result
 * equals the resource: the sections of the top pack, and of the frame pack and the palette pack inside it.
 *
 * @param block The unpacked resource.
 * @param size Its length.
 * @return 1 when the plain writer reproduces it byte for byte, 0 when it does not, -1 when the resource has no such shape.
 */
int inst_world_texture_rebuilds(const uint8_t *block, size_t size);

/**
 * Gives the unpacked bytes of one entry of the world's texture group.
 *
 * @param world The slice's bytes, big endian.
 * @param size The slice's length.
 * @param index The entry, 0 to the group's count.
 * @param owned Receives a malloc'd buffer the caller frees, or NULL when the entry was no RNC stream.
 * @param block Receives the entry's unpacked bytes.
 * @param block_size Receives their length.
 * @return 0 on success, -1 for an index or an entry that does not read.
 */
int inst_world_texture_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **block,
                             size_t *block_size);

/* One file of an exported texture. */
typedef struct {
    uint8_t *data;
    size_t size;
} InstWorldFile;

/* A texture resource as the files that stand for it: one indexed PNG per frame, then one palette strip per palette. A
 * palette strip is a PNG one pixel high with one pixel for each colour. The info bytes are kept as they are. */
typedef struct {
    uint8_t info[8];
    size_t frames, palettes;
    InstWorldFile *file; /* frames first, then palettes */
} InstWorldTextureFiles;

/**
 * Turns an unpacked texture resource into editable PNG files. The frame PNGs hold the pixels as palette indices, and show
 * the first palette's colours. The colours themselves are in the palette strips.
 *
 * @param block The unpacked resource.
 * @param size Its length.
 * @param out Receives the files, released with inst_world_texture_files_free.
 * @return 0 on success. -1 for a resource that cannot be held exactly: not three sections, a format other than 0, 1
 *         and 3, a frame whose length is not its pixels' or an odd palette. Then out is empty.
 */
int inst_world_texture_export(const uint8_t *block, size_t size, InstWorldTextureFiles *out);

/**
 * Builds the unpacked texture resource back from its files, whatever has been edited in them.
 *
 * @param in The files, as inst_world_texture_export gave them or as edited.
 * @param block Receives the resource, a malloc'd buffer the caller frees.
 * @param size Receives its length.
 * @return 0 on success, -1 when a file is damaged or does not match the info bytes: the wrong size, depth or kind.
 */
int inst_world_texture_import(const InstWorldTextureFiles *in, uint8_t **block, size_t *size);

/**
 * Releases exported files.
 *
 * @param files The files, may be empty.
 */
void inst_world_texture_files_free(InstWorldTextureFiles *files);

/**
 * Gives the unpacked bytes of one entry of the world's sprite group.
 *
 * @param world The slice's bytes, big endian.
 * @param size The slice's length.
 * @param index The entry, 0 to the group's count.
 * @param owned Receives a malloc'd buffer the caller frees, or NULL when the entry was no RNC stream.
 * @param bundle Receives the entry's unpacked bytes.
 * @param bundle_size Receives their length.
 * @return 0 on success, -1 for an index or an entry that does not read.
 */
int inst_world_sprite_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **bundle,
                            size_t *bundle_size);

/* A sprite bundle as the files that stand for it: one RGBA PNG for each frame, as wide and high as the picture is. The
 * bundle's id, its frame count and the kind of each frame (0 colour with opacity, 1 opacity only) are kept as they are.
 * What the picture does not show, the low bit of each colour and the padding columns of the tiles, rides in a private
 * chunk of the PNG and is only there when it is not the usual. */
typedef struct {
    uint16_t id;
    size_t frames;
    uint8_t *tags;
    InstWorldFile *file;
} InstWorldSpriteFiles;

/**
 * Turns an unpacked sprite bundle into editable PNG files.
 *
 * @param bundle The unpacked bundle.
 * @param size Its length.
 * @param out Receives the files, released with inst_world_sprite_files_free.
 * @return 0 on success, -1 for a bundle whose frames are not laid out back to back in the tiling the game's tool uses.
 */
int inst_world_sprite_export(const uint8_t *bundle, size_t size, InstWorldSpriteFiles *out);

/**
 * Builds the unpacked sprite bundle back from its files, whatever has been edited in them.
 *
 * @param in The files.
 * @param bundle Receives the bundle, a malloc'd buffer the caller frees.
 * @param size Receives its length.
 * @return 0 on success, -1 when a file is damaged, is not RGB or RGBA of 8 bits, is wider or higher than a bundle holds
 *         or carries a private chunk that does not fit its size.
 */
int inst_world_sprite_import(const InstWorldSpriteFiles *in, uint8_t **bundle, size_t *size);

/**
 * Releases exported sprite files.
 *
 * @param files The files, may be empty.
 */
void inst_world_sprite_files_free(InstWorldSpriteFiles *files);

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
