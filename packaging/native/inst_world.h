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
    unsigned format;                /* the info byte 0: 0 CI8, 1 CI4, 2 RGBA32, 3 CI4 with IA16 colours, 4 RGBA16, 5 I4 */
    unsigned width, height;         /* pixels: the log2 bytes of the info, or the tile lists' for 4 and 5 */
    size_t frames, palettes;
    size_t frame_bytes;             /* the first frame's length */
} InstWorldTexture;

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

/* One file of an exported sprite. */
typedef struct {
    uint8_t *data;
    size_t size;
} InstWorldFile;

/* One frame of a texture resource in one of its palettes, as plain RGBA rows top to bottom. */
typedef struct {
    uint32_t width, height;
    uint8_t *rgba; /* width * height * 4 bytes, malloc'd */
} InstWorldImage;

/**
 * Decodes one frame of an unpacked texture resource to RGBA, as the RDP samples it. Formats 0, 1 and 3 read their
 * texels through the palette (RGBA16 colours, or intensity and alpha for format 3), format 2 is RGBA32. Formats 4 and 5
 * load a mip chain through constant tile lists whatever the info says: level 0 is RGBA16 32 by 32 or I4 64 by 64, stored
 * as TMEM holds it, with the two 32 bit halves of each 64 bit word swapped on every odd row. I4 puts its intensity in
 * every channel, alpha too.
 *
 * @param block The unpacked resource.
 * @param size Its length.
 * @param frame The frame.
 * @param palette The palette, ignored by the formats that have none.
 * @param out Receives the image, its rgba freed by the caller.
 * @return 0 on success, -1 for a frame or palette that does not exist or is shorter than the format reads.
 */
int inst_world_texture_rgba(const uint8_t *block, size_t size, size_t frame, size_t palette, InstWorldImage *out);

/**
 * Gives the bytes of one frame or one palette of an unpacked texture resource, as the game holds them.
 *
 * @return 0 on success, -1 for a section that does not exist.
 */
int inst_world_texture_frame(const uint8_t *block, size_t size, size_t frame, const uint8_t **bytes, size_t *length);
int inst_world_texture_palette(const uint8_t *block, size_t size, size_t palette, const uint8_t **bytes, size_t *length);
/* The key of one frame (inst_world_frame_key over the block's info and the frame's bytes). 0 on success, -1 when the
 * block has no such frame or no info. */
int inst_world_texture_frame_key(const uint8_t *block, size_t size, size_t frame, uint64_t *key);

/* Whether a texture format reads its texels through a palette. */
static inline int inst_world_paletted(unsigned format) { return format == 0 || format == 1 || format == 3; }

/* The keys the runtime finds a texture's PNG by: 64 bit FNV-1a over bytes whose length the game's copy fixes. A frame's
 * key covers the format, the two log2 sizes of the info and the bytes its texels take. A palette's key covers its first
 * 16 colours as the game holds them after its colour mode: a frame key already names the texture, and the first 16
 * colours tell its palettes apart (the world pack test proves it for every texture of the ROM). Nothing past those
 * lengths is keyed: a block Textload_PrepareTextureVariation rebuilds has no closing offset, so the game's last section,
 * the palette, has no known end, and a short palette is followed by other bytes. */
#define INST_WORLD_KEY_SEED 0xcbf29ce484222325ull
static inline uint64_t inst_world_key(uint64_t key, const uint8_t *bytes, size_t size) {
    for (size_t i = 0; i < size; ++i)
        key = (key ^ bytes[i]) * 0x100000001b3ull;
    return key;
}
/* The bytes a frame's texels take: the row's bytes times the rows, at the size the texture is sampled at. */
static inline size_t inst_world_frame_bytes(const uint8_t info[4]) {
    static const uint8_t bits[6] = {8, 4, 32, 4, 16, 4};
    if (info[0] > 5)
        return 0;
    const unsigned log2_w = info[0] == 4 ? 5u : info[0] == 5 ? 6u : info[2] < 9 ? info[2] : 9u;
    const unsigned log2_h = info[0] == 4 ? 5u : info[0] == 5 ? 6u : info[3] < 9 ? info[3] : 9u;
    return ((size_t)bits[info[0]] * ((size_t)1 << log2_w) + 7) / 8 * ((size_t)1 << log2_h);
}
static inline uint64_t inst_world_frame_key(const uint8_t info[4], const uint8_t *frame, size_t size) {
    const uint8_t head[3] = {info[0], info[2], info[3]};
    const size_t read = inst_world_frame_bytes(info);
    return inst_world_key(inst_world_key(INST_WORLD_KEY_SEED, head, sizeof head), frame, size < read ? size : read);
}
static inline uint64_t inst_world_palette_key(const uint8_t *palette, size_t size) {
    return inst_world_key(INST_WORLD_KEY_SEED, palette, size < 32u ? size : 32u);
}

/* The colour modes Textload_PrepareTextureVariation applies to the RGBA16 palettes of formats 0 and 1 in place: 0 as
 * stored, 1 red and green swapped, 2 red for green, 3 green for red, 4 the game's grey. One RGBA16 colour in, one out. */
enum { INST_WORLD_COLOUR_MODES = 5 };
static inline unsigned inst_world_recolour(unsigned mode, unsigned v) {
    const unsigned r = v >> 8 & 0xF8u, g = v >> 3 & 0xF8u, b = v << 2 & 0xF8u, a = v & 1u;
    switch (mode) {
    case 1: return (g << 8 | r << 3 | b >> 2 | a) & 0xFFFFu;
    case 2: return (r << 8 | r << 3 | b >> 2 | a) & 0xFFFFu;
    case 3: return (g << 8 | g << 3 | b >> 2 | a) & 0xFFFFu;
    case 4: return ((r + b + g) / 12u | a) & 0xFFFFu;
    default: return v;
    }
}

/* The key index of the world textures (inst_images.h) has lines "f <key> <entry> <frame>" and
 * "p <key> <entry> <palette> <mode> <bytes> <whole key>": the palette's key over its first 16 colours, its length and
 * the key of all its bytes, which picks one palette among those whose first 16 colours agree. Keys are 16 hex digits. */

/**
 * Unpacks one root group of the world slice, whole. A group that is no RNC stream comes back as it is.
 *
 * @param world The slice's bytes, big endian.
 * @param size The slice's length.
 * @param group The root group, 0 to the root count.
 * @param owned Receives a malloc'd buffer the caller frees, or NULL when the group was plain bytes.
 * @param bytes Receives the group's bytes.
 * @param length Receives their length.
 * @return 0 on success, -1 for a group that is missing, empty or does not unpack.
 */
int inst_world_group_bytes(const uint8_t *world, size_t size, unsigned group, uint8_t **owned, const uint8_t **bytes,
                           size_t *length);

/**
 * Counts the entries of a root group that is a directory.
 *
 * @param world The slice's bytes.
 * @param size The slice's length.
 * @param group The root group.
 * @param count Receives the entry count.
 * @return 0 on success, -1 for a group that does not read.
 */
int inst_world_group_count(const uint8_t *world, size_t size, unsigned group, size_t *count);

/**
 * Unpacks one entry of a root group that is a directory. An entry that is no RNC stream comes back as it is.
 *
 * @param world The slice's bytes.
 * @param size The slice's length.
 * @param group The root group.
 * @param index The entry.
 * @param owned Receives a malloc'd buffer the caller frees, or NULL when the entry was plain bytes.
 * @param bytes Receives the entry's bytes.
 * @param length Receives their length.
 * @return 0 on success, -1 for an index that does not exist, an empty entry or one that does not unpack.
 */
int inst_world_group_entry(const uint8_t *world, size_t size, unsigned group, size_t index, uint8_t **owned,
                           const uint8_t **bytes, size_t *length);

/**
 * Gives one section of a pack of {count, count + 1 offsets, sections}.
 *
 * @param pack The pack.
 * @param size Its length.
 * @param index The section.
 * @param out Receives the section's bytes.
 * @param length Receives their length.
 * @return 0 on success, -1 for a pack or section that does not fit.
 */
int inst_world_pack_section(const uint8_t *pack, size_t size, size_t index, const uint8_t **out, size_t *length);

/**
 * Gives the section count of a pack.
 *
 * @param pack The pack.
 * @param size Its length.
 * @return The count, 0 for a buffer that is no pack.
 */
size_t inst_world_pack_count(const uint8_t *pack, size_t size);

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
