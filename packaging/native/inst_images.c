/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world texture export of inst_images.h. */
#include "packaging/native/inst_images.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "code/qcommon/com_letters.h"
#include "mwui_theme.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include "packaging/native/inst_title.h"
#include "packaging/native/inst_world.h"
#include "skin_pixels.h"

/* The sprite of group 16 that is the menu whoosh sweep, and the frames it holds. */
enum { WHOOSH_SPRITE_ID = 103, WHOOSH_FRAMES = 12 };

/* The menu resource archive at the start of the graphics slice: word 0 is the texture table, word 1 its end, word 16 the
 * image block. A record is 28 bytes: bits per pixel at 8, width at 10, height at 12, colours at 14, image at 20, palette
 * at 24. Record 0 is the title picture (inst_title.h), record 1 the cartridge rock and record 7 the rock's inset. */
enum { ARCHIVE = 0x200000, TABLE_WORD = 0, TABLE_END_WORD = 1, IMAGES_WORD = 16, RECORD_BYTES = 28, ROCK_RECORD = 1,
       ROCK_INSET_RECORD = 7 };

/** A growing text buffer for the key index. */
typedef struct {
    char *text;
    size_t size, capacity;
} IndexText;

/** An RGBA picture, 4 bytes a pixel. */
typedef struct {
    uint8_t *rgba;
    uint32_t width, height;
} Picture;

/**
 * Fails for a bad argument.
 * @return -1, with errno EINVAL.
 */
static int invalid(void)
{
    errno = EINVAL;
    return -1;
}

/**
 * Fails for cartridge bytes that do not read.
 * @return -1, with errno EILSEQ.
 */
static int malformed(void)
{
    errno = EILSEQ;
    return -1;
}

/**
 * Builds the path of a name below a folder.
 * @param out Receives the path.
 * @param dir The folder.
 * @param name The name.
 * @return 0 on success, -1 with errno ENAMETOOLONG.
 */
static int join(char out[4096], const char *dir, const char *name)
{
    if (snprintf(out, 4096, "%s/%s", dir, name) < 4096) return 0;
    errno = ENAMETOOLONG;
    return -1;
}

/**
 * Reads a big endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/**
 * Appends one line to the index text.
 * @param t The text.
 * @param line A NUL terminated line.
 * @return 0 on success, -1 when memory is gone.
 */
static int index_line(IndexText *t, const char *line)
{
    const size_t n = strlen(line);
    if (t->size + n + 1 > t->capacity) {
        size_t capacity = t->capacity ? 2 * t->capacity : (size_t)1 << 16;
        while (capacity < t->size + n + 1) capacity *= 2;
        char *grown = realloc(t->text, capacity);
        if (!grown) return -1;
        t->text = grown;
        t->capacity = capacity;
    }
    memcpy(t->text + t->size, line, n + 1);
    t->size += n;
    return 0;
}

/**
 * Makes one folder, which may already exist.
 * @param path The folder.
 * @return 0 when the folder is there, -1 otherwise.
 */
static int make_dir(const char *path)
{
    return mkdir(path, 0755) && errno != EEXIST ? -1 : 0;
}

/**
 * Tells whether a file exists.
 * @param path The path.
 * @return True when stat finds it.
 */
static bool exists(const char *path)
{
    struct stat st;
    return !stat(path, &st);
}

/**
 * Builds the file name of one world image.
 * @param out Receives the name relative to the images/world folder.
 * @param capacity Room in out.
 * @param frame_key The frame key.
 * @param palette_key The palette key, 0 for a texture with no palette.
 * @return 0 on success, -1 when the name does not fit.
 */
int inst_images_name(char *out, size_t capacity, uint64_t frame_key, uint64_t palette_key)
{
    const int n = snprintf(out, capacity, INST_IMAGES_NAME, (unsigned long long)frame_key, (unsigned long long)palette_key);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

/**
 * Applies a game colour mode to every colour of a palette.
 * @param palette The palette bytes, modified in place.
 * @param size Their length.
 * @param mode The colour mode, 0 to INST_WORLD_COLOUR_MODES - 1.
 */
static void recolour(uint8_t *palette, size_t size, unsigned mode)
{
    for (size_t c = 0; c + 1 < size; c += 2) {
        const unsigned v = inst_world_recolour(mode, (unsigned)palette[c] << 8 | palette[c + 1]);
        palette[c] = (uint8_t)(v >> 8);
        palette[c + 1] = (uint8_t)v;
    }
}

/**
 * Writes an RGBA picture as one PNG file.
 * @param path The file path.
 * @param picture The picture.
 * @param write The file writer.
 * @return 0 on success, -1 with errno set.
 */
static int write_picture(const char *path, const Picture *picture, InstWriteFile write)
{
    InstPng png = {.width = picture->width, .height = picture->height, .depth = 8, .type = INST_PNG_RGBA,
                   .stride = 4 * (size_t)picture->width, .rows = picture->rgba};
    uint8_t *bytes = nullptr;
    size_t bytes_size = 0;
    if (inst_png_write(&png, &bytes, &bytes_size)) {
        errno = ENOMEM;
        return -1;
    }
    const int bad = write(path, bytes, bytes_size);
    free(bytes);
    return bad ? -1 : 0;
}

/**
 * Writes the PNG of one frame in one palette of a block copy, once per name.
 * @param dir The images/world folder.
 * @param copy A private copy of the unpacked texture resource, its palette already recoloured.
 * @param size Its length.
 * @param frame The frame.
 * @param palette The palette, 0 for a texture with no palette.
 * @param frame_key The frame key.
 * @param palette_key The palette key of the recoloured palette, 0 for none.
 * @param write The file writer.
 * @param written Counts the files written.
 * @return 0 on success, -1 with errno set.
 */
static int write_image(const char *dir, const uint8_t *copy, size_t size, size_t frame, size_t palette,
                       uint64_t frame_key, uint64_t palette_key, InstWriteFile write, size_t *written)
{
    char name[48], path[4096];
    if (inst_images_name(name, sizeof name, frame_key, palette_key) ||
        snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (exists(path)) return 0; /* the same frame in the same first 16 colours: one file */
    InstWorldImage image;
    if (inst_world_texture_rgba(copy, size, frame, palette, &image)) return malformed();
    const Picture picture = {image.rgba, image.width, image.height};
    const int bad = write_picture(path, &picture, write);
    free(image.rgba);
    if (bad) return errno == EEXIST ? 0 : -1;
    ++*written;
    return 0;
}

int inst_images_variation_name(const uint8_t *block, size_t size, size_t frame, size_t palette, unsigned mode, char *out,
                               size_t capacity)
{
    InstWorldTexture shape;
    uint64_t frame_key, palette_key = 0;
    if (inst_world_texture_shape(block, size, &shape) || inst_world_texture_frame_key(block, size, frame, &frame_key)) return -1;
    if (inst_world_paletted(shape.format)) {
        const uint8_t *source;
        size_t bytes;
        uint8_t keyed[32]; /* the colours a palette key covers */
        if (inst_world_texture_palette(block, size, palette, &source, &bytes)) return -1;
        if (bytes > sizeof keyed) bytes = sizeof keyed;
        memcpy(keyed, source, bytes);
        recolour(keyed, bytes, mode);
        palette_key = inst_world_palette_key(keyed, bytes);
    }
    return inst_images_name(out, capacity, frame_key, palette_key);
}

unsigned inst_images_modes(unsigned format)
{
    return inst_world_paletted(format) && format != 3 ? INST_WORLD_COLOUR_MODES : 1u;
}

/** The export of one texture entry. */
typedef struct {
    const char *dir;             /* the images/world folder */
    size_t entry;                /* the entry's place in the texture group */
    const uint8_t *block;        /* the unpacked resource */
    size_t size;
    const InstWorldTexture *shape;
    uint8_t *copy;               /* of the resource, whose palettes the colour modes change */
    IndexText *index;
    InstWriteFile write;
    size_t *written;             /* counts the files written */
} EntryExport;

/**
 * Adds the index line of one recoloured palette.
 * @param e The entry.
 * @param at The palette's place in the resource.
 * @param palette_size Its bytes.
 * @param palette The palette.
 * @param mode The colour mode.
 * @return 0 on success, -1 when memory is gone.
 */
static int index_palette(const EntryExport *e, size_t at, size_t palette_size, size_t palette, unsigned mode)
{
    char line[96];
    const uint8_t *colours = e->copy + at;
    snprintf(line, sizeof line, "p %016llx %zu %zu %u %zu %016llx\n",
             (unsigned long long)inst_world_palette_key(colours, palette_size), e->entry, palette, mode, palette_size,
             (unsigned long long)Com_Fnv64Bytes(COM_FNV64_OFFSET, colours, palette_size));
    return index_line(e->index, line);
}

/**
 * Writes one frame in one palette in every colour mode. The first frame adds the index lines of the palette.
 * @param e The entry.
 * @param frame The frame.
 * @param palette The palette.
 * @param frame_key The frame key.
 * @return 0 on success, -1 with errno set.
 */
static int export_modes(const EntryExport *e, size_t frame, size_t palette, uint64_t frame_key)
{
    const uint8_t *source;
    size_t palette_size;
    if (inst_world_texture_palette(e->block, e->size, palette, &source, &palette_size)) return -1;
    const size_t at = (size_t)(source - e->block);
    const unsigned modes = inst_images_modes(e->shape->format);
    for (unsigned mode = 0; mode < modes; ++mode) {
        memcpy(e->copy + at, source, palette_size);
        recolour(e->copy + at, palette_size, mode);
        const uint64_t palette_key = inst_world_palette_key(e->copy + at, palette_size);
        if (write_image(e->dir, e->copy, e->size, frame, palette, frame_key, palette_key, e->write, e->written)) return -1;
        if (frame == 0 && index_palette(e, at, palette_size, palette, mode)) return -1;
    }
    memcpy(e->copy + at, source, palette_size);
    return 0;
}

/**
 * Writes every frame of one texture entry in every palette and colour mode and adds its index lines.
 * @param e The entry.
 * @return 0 on success, -1 with errno set.
 */
static int export_entry(const EntryExport *e)
{
    const bool paletted = inst_world_paletted(e->shape->format);
    for (size_t f = 0; f < e->shape->frames; ++f) {
        char line[96];
        uint64_t frame_key;
        if (inst_world_texture_frame_key(e->block, e->size, f, &frame_key)) return -1;
        snprintf(line, sizeof line, "f %016llx %zu %zu\n", (unsigned long long)frame_key, e->entry, f);
        if (index_line(e->index, line)) return -1;
        if (!paletted) {
            if (write_image(e->dir, e->copy, e->size, f, 0, frame_key, 0, e->write, e->written)) return -1;
            continue;
        }
        for (size_t p = 0; p < e->shape->palettes; ++p)
            if (export_modes(e, f, p, frame_key)) return -1;
    }
    return 0;
}

/**
 * Reads one texture entry and exports it.
 * @param world The world slice.
 * @param size Its length.
 * @param count The entries of the group, for the message.
 * @param e The entry, its block, shape and copy set here.
 * @return 0 on success, -1 with errno set. An entry that is no readable texture is EILSEQ.
 */
static int export_texture(const uint8_t *world, size_t size, size_t count, EntryExport e)
{
    uint8_t *owned = nullptr;
    InstWorldTexture shape;
    bool readable = !inst_world_texture_block(world, size, e.entry, &owned, &e.block, &e.size) &&
                    !inst_world_texture_shape(e.block, e.size, &shape);
    if (readable && inst_world_paletted(shape.format)) readable = shape.palettes != 0;
    if (!readable) {
        free(owned);
        fprintf(stderr, "import: world texture entry %zu of %zu holds no readable texture\n", e.entry, count);
        return malformed();
    }
    int result = -1;
    e.shape = &shape;
    e.copy = malloc(e.size ? e.size : 1);
    if (e.copy) {
        memcpy(e.copy, e.block, e.size);
        result = export_entry(&e);
    }
    free(e.copy);
    free(owned);
    return result;
}

/**
 * Reads how many entries the texture group of a world slice has.
 * @param world The world slice.
 * @param size Its length, past the group table.
 * @param count Receives the entries, at least one.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int texture_count(const uint8_t *world, size_t size, size_t *count)
{
    const size_t start = be32(world + 4 * (INST_WORLD_GROUP_TEXTURES + 1)), end = be32(world + 4 * (INST_WORLD_GROUP_TEXTURES + 2));
    if (start > size || size - start < 8) return malformed();
    if (end > size || end < start) return malformed();
    *count = be32(world + start);
    return !*count || *count > (size - start - 8) / 4 ? malformed() : 0;
}

/**
 * Exports the texture group of a world slice below stage/images/world.
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of PNG files written, may be nullptr.
 * @return 0 on success, -1 with errno set.
 */
/**
 * Makes stage/images/world and names it.
 * @param stage The staging folder, which already exists.
 * @param dir Receives the folder.
 * @param index Receives the path of its index file.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int world_dir(const char *stage, char dir[4096], char index[4096])
{
    char top[4096];
    if (join(top, stage, "textures") || join(dir, stage, INST_IMAGES_DIR) || join(index, dir, INST_IMAGES_INDEX)) return -1;
    return make_dir(top) || make_dir(dir) ? -1 : 0;
}

int inst_images_export(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written)
{
    char dir[4096], path[4096];
    size_t local = 0, count = 0;
    if (!written) written = &local;
    *written = 0;
    if (!stage || !world || !write) return invalid();
    if (size < 4u * (INST_WORLD_GROUP_TEXTURES + 3u)) return invalid();
    if (texture_count(world, size, &count) || world_dir(stage, dir, path)) return -1;
    IndexText index = {0};
    int result = 0;
    for (size_t i = 0; !result && i < count; ++i) {
        const EntryExport e = {.dir = dir, .entry = i, .index = &index, .write = write, .written = written};
        result = export_texture(world, size, count, e);
    }
    if (!result && !*written) result = malformed();
    if (!result) result = write(path, (const uint8_t *)(index.text ? index.text : ""), index.size);
    free(index.text);
    return result;
}

/**
 * Makes stage/images/ui and names it.
 * @param stage The staging folder, which already exists.
 * @param dir Receives the images/ui folder path.
 * @param capacity Room in dir.
 * @return 0 when the folder is there, -1 with errno set.
 */
static int ui_dir(const char *stage, char *dir, size_t capacity)
{
    char top[4096];
    if (snprintf(top, sizeof top, "%s/textures", stage) >= (int)sizeof top ||
        snprintf(dir, capacity, "%s/" INST_IMAGES_UI_DIR, stage) >= (int)capacity) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return make_dir(top) || make_dir(dir) ? -1 : 0;
}

/**
 * Reads a signed big endian 16 bit word.
 * @param p Two readable bytes.
 * @return The word.
 */
static int be16s(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
}

/**
 * Decodes a colour. One whose 5551 alpha bit is clear is transparent.
 * @param p Two bytes, 5551.
 * @param out Receives the RGBA pixel.
 */
static void colour_5551(const uint8_t *p, uint8_t out[4])
{
    const unsigned word = (unsigned)be16s(p) & 0xffffu;
    out[0] = (uint8_t)((word >> 11 & 31) * 255 / 31);
    out[1] = (uint8_t)((word >> 6 & 31) * 255 / 31);
    out[2] = (uint8_t)((word >> 1 & 31) * 255 / 31);
    out[3] = word & 1 ? 255 : 0;
}

/** One 8 bit colour indexed texture of the menu resource archive. */
typedef struct {
    int width, height, colours;
    size_t stride;
    const uint8_t *pixels, *palette;
} ArchiveTexture;

/**
 * Finds one record of the archive's texture table.
 * @param rom The ROM.
 * @param size Its length.
 * @param index The record.
 * @param images Receives the place of the image block in the archive.
 * @return The record, nullptr when the table or the block is not inside the archive.
 */
static const uint8_t *archive_record(const uint8_t *rom, size_t size, size_t index, size_t *images)
{
    if (size < (size_t)ARCHIVE + 4u * (IMAGES_WORD + 1u)) return nullptr;
    const uint8_t *header = rom + ARCHIVE;
    const size_t table = be32(header + 4 * TABLE_WORD), end = be32(header + 4 * TABLE_END_WORD), room = size - ARCHIVE;
    *images = be32(header + 4 * IMAGES_WORD);
    if (end < table || end > room) return nullptr;
    if (index >= (end - table) / RECORD_BYTES || *images >= room) return nullptr;
    return header + table + index * RECORD_BYTES;
}

/**
 * Reads one record of the archive's texture table and checks that its pixels and colours lie in the archive.
 * @param rom The ROM.
 * @param size Its length.
 * @param index The record.
 * @param t Receives the texture.
 * @return True for a texture that reads.
 */
static bool archive_texture(const uint8_t *rom, size_t size, size_t index, ArchiveTexture *t)
{
    size_t images = 0;
    const uint8_t *record = archive_record(rom, size, index, &images);
    if (!record) return false;
    const int bits = be16s(record + 8), w = be16s(record + 10), h = be16s(record + 12), colours = be16s(record + 14);
    const size_t image = be32(record + 20), palette = be32(record + 24), room = size - ARCHIVE - images;
    const size_t stride = (size_t)((w + 7) & ~7);
    if (bits != 8 || w < 16 || h < 16) return false;
    if (w > INST_TITLE_MAX || h > INST_TITLE_MAX) return false;
    if (colours < 1 || colours > 256) return false;
    if (image > room || stride * (size_t)h > room - image) return false;
    if (palette > room || 2u * (size_t)colours > room - palette) return false;
    const uint8_t *block = rom + ARCHIVE + images;
    *t = (ArchiveTexture){w, h, colours, stride, block + image, block + palette};
    return true;
}

/**
 * Decodes one 8 bit colour indexed texture of the menu resource archive. A colour whose 5551 alpha bit is clear is
 * transparent.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param index The record of the texture table.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return A malloc'd RGBA buffer the caller frees, nullptr for a record that does not read.
 */
uint8_t *inst_images_archive_texture(const uint8_t *rom, size_t size, size_t index, uint32_t *width, uint32_t *height)
{
    ArchiveTexture t;
    if (!archive_texture(rom, size, index, &t)) return nullptr;
    uint8_t *out = malloc((size_t)t.width * (size_t)t.height * 4);
    if (!out) return nullptr;
    uint8_t colour[256][4] = {{0}};
    for (int i = 0; i < t.colours; ++i) colour_5551(t.palette + 2u * (unsigned)i, colour[i]);
    for (int y = 0; y < t.height; ++y) {
        const uint8_t *src_row = t.pixels + (size_t)y * t.stride;
        uint8_t *dst_row = out + (size_t)y * (size_t)t.width * 4u;
        for (int x = 0; x < t.width; ++x) {
            const uint8_t pixel = src_row[x];
            if (pixel >= t.colours) {
                free(out);
                return nullptr;
            }
            memcpy(dst_row + 4 * x, colour[pixel], 4);
        }
    }
    *width = (uint32_t)t.width;
    *height = (uint32_t)t.height;
    return out;
}

/**
 * Reads one sprite of the world's sprite group as picture files.
 * @param world The world slice.
 * @param size Its length.
 * @param entry The sprite's place in the group.
 * @param files Receives the files, released by the caller.
 * @return 0 on success, -1 with errno EILSEQ.
 */
static int sprite_files(const uint8_t *world, size_t size, size_t entry, InstWorldSpriteFiles *files)
{
    uint8_t *owned = nullptr;
    const uint8_t *block;
    size_t block_size = 0;
    const int unreadable =
        inst_world_sprite_block(world, size, entry, &owned, &block, &block_size) || inst_world_sprite_export(block, block_size, files);
    free(owned);
    return unreadable ? malformed() : 0;
}

/**
 * Writes every frame of one sprite at its pack path.
 * @param stage The staging folder.
 * @param entry The sprite's place in the group.
 * @param files The sprite.
 * @param write Writes one new file.
 * @param written Counts the files written.
 * @return 0 on success, -1 with errno set.
 */
static int write_frames(const char *stage, size_t entry, const InstWorldSpriteFiles *files, InstWriteFile write, size_t *written)
{
    for (size_t k = 0; k < files->frames; ++k) {
        char name[64], path[4096];
        if (inst_images_sprite_path(name, sizeof name, entry, files->id, k)) {
            errno = ENAMETOOLONG;
            return -1;
        }
        if (join(path, stage, name) || write(path, files->file[k].data, files->file[k].size)) return -1;
        ++*written;
    }
    return 0;
}

/**
 * Exports the menu whoosh sweep, the 13 frames of sprite 103 of the world's sprite group.
 * @param stage The staging folder, which already exists.
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param write Writes one new file.
 * @param written Receives the number of files written, may be nullptr.
 * @return 0 on success, -1 with errno set. A slice with no whoosh sprite or one of another frame count is EILSEQ.
 */
int inst_images_export_whoosh(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written)
{
    char dir[4096];
    size_t count = 0, local = 0;
    if (!written) written = &local;
    *written = 0;
    if (!stage || !world || !write) return invalid();
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count) || !count) return malformed();
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    for (size_t i = 0; i < count; ++i) {
        InstWorldSpriteFiles files;
        if (sprite_files(world, size, i, &files)) return -1;
        if (files.id != WHOOSH_SPRITE_ID) {
            inst_world_sprite_files_free(&files);
            continue;
        }
        const int result = files.frames == WHOOSH_FRAMES ? write_frames(stage, i, &files, write, written) : malformed();
        inst_world_sprite_files_free(&files);
        return result;
    }
    return malformed();
}

int inst_images_sprite_path(char *out, size_t capacity, size_t entry, unsigned id, size_t frame)
{
    const int n = id == WHOOSH_SPRITE_ID ? snprintf(out, capacity, INST_IMAGES_UI_DIR "/whoosh_%02zu.png", frame)
                                         : snprintf(out, capacity, INST_IMAGES_SPRITES_DIR "/%04zu/f%02zu.png", entry, frame);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_images_export_sprites(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written)
{
    size_t count = 0, local = 0;
    if (!written) written = &local;
    *written = 0;
    if (!stage || !world || !write) return invalid();
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count) || !count) return malformed();
    for (size_t i = 0; i < count; ++i) {
        InstWorldSpriteFiles files;
        if (sprite_files(world, size, i, &files)) {
            fprintf(stderr, "import: sprite bundle %zu of %zu does not read\n", i, count);
            return malformed();
        }
        const int result = files.id == WHOOSH_SPRITE_ID ? 0 : write_frames(stage, i, &files, write, written);
        inst_world_sprite_files_free(&files);
        if (result) return -1;
    }
    return 0;
}

/** The title logo in the 284x222 precomposed splash and the 284x183 rock behind it, which starts ART_TOP rows down. */
enum {
    ART_WIDTH = 284,
    ART_TOP = 11,
    INSET_X = 18,
    INSET_Y = 110,
    BOX_X0 = 31,
    BOX_Y0 = 50,
    BOX_X1 = 249,
    BOX_Y1 = 146,
};

/**
 * Clamps a share to 0 and 1.
 * @param value The share.
 * @return The clamped share.
 */
static float clamp_unit(float value)
{
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    return value;
}

/**
 * Draws the rock's inset over the rock. An inset that does not fit is left out.
 * @param clean The rock, changed.
 * @param inset The inset.
 */
static void plug_inset(const Picture *clean, const Picture *inset)
{
    if (INSET_X + inset->width > clean->width || INSET_Y + inset->height > clean->height) return;
    for (uint32_t y = 0; y < inset->height; ++y) {
        for (uint32_t x = 0; x < inset->width; ++x) {
            const uint8_t *sp = inset->rgba + ((size_t)y * inset->width + x) * 4u;
            uint8_t *dp = clean->rgba + ((size_t)(INSET_Y + y) * clean->width + (INSET_X + x)) * 4u;
            if (sp[3]) memcpy(dp, sp, 4u);
        }
    }
}

/**
 * Measures how much darker the splash shows a row of the rock, on pixels the logo and its shadow leave free.
 * @param splash_row The row of the splash.
 * @param rock_row The same row of the rock.
 * @return The splash's light as a share of the rock's.
 */
static float ring_light(const uint8_t *splash_row, const uint8_t *rock_row)
{
    static const uint32_t k_taps[4] = {6, 12, 260, 268};
    float lit = 0.0f, bare = 0.0f;
    for (int t = 0; t < 4; ++t) {
        const uint8_t *fp = splash_row + k_taps[t] * 4u;
        const uint8_t *rp = rock_row + k_taps[t] * 4u;
        lit += (0.299f * fp[0] + 0.587f * fp[1] + 0.114f * fp[2]) / 255.0f;
        bare += (0.299f * rp[0] + 0.587f * rp[1] + 0.114f * rp[2]) / 255.0f;
    }
    return clamp_unit(bare > 1e-3f ? lit / bare : 1.0f);
}

/**
 * Lifts one pixel off the rock: the logo's own colour, or black for its shadow.
 * @param fp The pixel of the splash.
 * @param rp The pixel of the rock.
 * @param ring The light of the row.
 * @param dp Receives the RGBA pixel.
 */
static void lift_pixel(const uint8_t *fp, const uint8_t *rp, float ring, uint8_t *dp)
{
    const float fr = fp[0] / 255.0f, fg = fp[1] / 255.0f, fb = fp[2] / 255.0f;
    const float gr = (rp[0] / 255.0f) * ring, gg = (rp[1] / 255.0f) * ring, gb = (rp[2] / 255.0f) * ring;
    const float dr = fr - gr, dg = fg - gg, db = fb - gb;
    const float dist = sqrtf(dr * dr + dg * dg + db * db) * 255.0f;
    const float a = clamp_unit((dist - 18.0f) / 26.0f);
    const float lr = 0.299f * gr + 0.587f * gg + 0.114f * gb;
    const float lf = 0.299f * fr + 0.587f * fg + 0.114f * fb;
    const bool darker = fr <= gr + 6.0f / 255.0f && fg <= gg + 6.0f / 255.0f && fb <= gb + 6.0f / 255.0f;
    if (darker && lr > 20.0f / 255.0f) {
        const float sa = clamp_unit((1.0f - lf / lr) * a);
        dp[0] = dp[1] = dp[2] = 0;
        dp[3] = (uint8_t)lroundf(sa * 255.0f);
    } else {
        memcpy(dp, fp, 3);
        dp[3] = (uint8_t)lroundf(a * 255.0f);
    }
}

/**
 * Lifts the TUROK RAGE WARS title logo and its baked drop shadow out of the 284x222 precomposed splash against the
 * aligned 284x183 rock plugged with its 67x73 inset at (18, 110). Matches the 1.0 kTitleLogoBox (31..249, 43..139) and
 * kTitleLogoRingTaps (6, 12, 260, 268) so images/ui/logo.png is a clean transparent sprite over any aspect ratio.
 * @param splash The decoded splash.
 * @param rock The decoded rock.
 * @param inset The decoded inset of the rock.
 * @param logo Receives the lifted logo, its pixels freed by the caller. They stay nullptr when the inputs are smaller
 *             than the cartridge art or memory is gone.
 */
static void lift_title_logo(const Picture *splash, const Picture *rock, const Picture *inset, Picture *logo)
{
    if (splash->width < ART_WIDTH || splash->height < ART_TOP + BOX_Y1) return;
    if (rock->width < ART_WIDTH || rock->height < BOX_Y1) return;
    const size_t bytes = (size_t)rock->width * (size_t)rock->height * 4u;
    uint8_t *cleaned = malloc(bytes);
    if (!cleaned) return;
    const Picture clean = {cleaned, rock->width, rock->height};
    memcpy(clean.rgba, rock->rgba, bytes);
    plug_inset(&clean, inset);
    *logo = (Picture){.width = BOX_X1 - BOX_X0, .height = BOX_Y1 - BOX_Y0};
    logo->rgba = calloc((size_t)logo->width * (size_t)logo->height, 4u);
    for (uint32_t y = BOX_Y0; logo->rgba && y < BOX_Y1; ++y) {
        const uint8_t *splash_row = splash->rgba + (size_t)(y + ART_TOP) * splash->width * 4u;
        const uint8_t *rock_row = clean.rgba + (size_t)y * clean.width * 4u;
        uint8_t *logo_row = logo->rgba + (size_t)(y - BOX_Y0) * logo->width * 4u;
        const float ring = ring_light(splash_row, rock_row);
        for (uint32_t x = BOX_X0; x < BOX_X1; ++x)
            lift_pixel(splash_row + x * 4u, rock_row + x * 4u, ring, logo_row + (x - BOX_X0) * 4u);
    }
    free(clean.rgba);
}

/* Archive fonts of the menu resource archive: Font 0 is the menu font, Font 1 the thin 6 pixel title prompt font. The
 * HUD font is sprite 2 of the world's sprite group and comes from inst_images_export_font. */
enum { MENU_FONT_INDEX = 0, PROMPT_FONT_INDEX = 1, FONT_BANKS_MAX = 16 };

/* Names an archive font: the menu font, the prompt font, or a font no screen of the port draws by its number. */
static int font_stem(char *out, size_t capacity, unsigned font)
{
    int n;
    if (font == MENU_FONT_INDEX)
        n = snprintf(out, capacity, "menu_font");
    else
        n = font == PROMPT_FONT_INDEX ? snprintf(out, capacity, "prompt_font")
                                      : snprintf(out, capacity, "font_%u", font);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_images_font_path(char *out, size_t capacity, unsigned font, unsigned bank)
{
    char stem[32];
    if (font_stem(stem, sizeof stem, font)) return -1;
    const int n = bank ? snprintf(out, capacity, INST_IMAGES_FONTS_DIR "/%s_%u.png", stem, bank)
                       : snprintf(out, capacity, INST_IMAGES_FONTS_DIR "/%s.png", stem);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_images_font_metrics_path(char *out, size_t capacity, unsigned font)
{
    char stem[32];
    if (font_stem(stem, sizeof stem, font)) return -1;
    const int n = snprintf(out, capacity, "data/ui_%s.bin", stem);
    return n < 0 || (size_t)n >= capacity ? -1 : 0;
}

int inst_images_font_count(const uint8_t *rom, size_t size, size_t *count)
{
    enum { TABLE_LENGTH_WORD = 3, FONT_BYTES = 32 };
    if (!rom || !count || size < (size_t)ARCHIVE + 84u) {
        errno = EILSEQ;
        return -1;
    }
    const size_t length = be32(rom + ARCHIVE + 4u * TABLE_LENGTH_WORD);
    if (!length || length % FONT_BYTES || length > size - ARCHIVE) {
        errno = EILSEQ;
        return -1;
    }
    *count = length / FONT_BYTES;
    return 0;
}

/** One archive font, checked to lie in the archive. */
typedef struct {
    const uint8_t *glyphs;   /* 96 records of 8 bytes */
    const uint8_t *bits;     /* the bitmaps of every font */
    size_t bits_size;
    const uint8_t *palettes; /* one for each bank */
    size_t palette_stride;
    int colours, vertical_offset, line_height, bank_count, letter_spacing;
    int cell; /* the side of one atlas cell */
    int grave_rows; /* the rows the accent of À stands on, for a font that gets our Ù, else 0 */
} ArchiveFont;

/** One glyph of an archive font. */
typedef struct {
    int width, height, pitch; /* pitch counts pixels, two a byte */
    size_t bitmap, stride;
} Glyph;

enum { GLYPHS = 96, GLYPH_BYTES = 8, FONT_METRICS_BYTES = GLYPHS * 2 + 4 * 2, ATLAS_COLUMNS = 16, ATLAS_ROWS = 6 };

/**
 * Reads the place and length of one block of the archive.
 * @param header The archive.
 * @param room Its length.
 * @param word The header word of the place. The length follows it.
 * @param length Receives the length.
 * @return The block, nullptr when it runs past the archive.
 */
static const uint8_t *archive_block(const uint8_t *header, size_t room, unsigned word, size_t *length)
{
    const size_t at = be32(header + 4u * word);
    *length = be32(header + 4u * (word + 1u));
    return at > room || *length > room - at ? nullptr : header + at;
}

/**
 * Counts the banks of the fonts before one. The palette table holds one offset a bank, in font order.
 * @param table The font table.
 * @param font The font.
 * @param record_bytes The bytes of one font record.
 * @param banks Receives the count.
 * @return False for a font with a bank count out of range.
 */
static bool banks_before(const uint8_t *table, unsigned font, size_t record_bytes, size_t *banks)
{
    *banks = 0;
    for (unsigned f = 0; f < font; ++f) {
        const int count = be16s(table + f * record_bytes + 14);
        if (count < 0 || count > FONT_BANKS_MAX) return false;
        *banks += (size_t)count;
    }
    return true;
}

/**
 * Checks the numbers of a font's record.
 * @param f The font.
 * @return True for a line height, a bank count and a palette size in range.
 */
static bool font_numbers_ok(const ArchiveFont *f)
{
    if (f->line_height <= 0 || f->bank_count < 1 || f->bank_count > FONT_BANKS_MAX) return false;
    return f->colours >= 2 && f->colours <= 256;
}

/**
 * Reads the record of one archive font and finds its glyphs and palettes.
 * @param rom The ROM.
 * @param size Its length.
 * @param font The font.
 * @param f Receives the font, its cell not yet set.
 * @return True for a font whose tables lie in the archive.
 */
static bool archive_font(const uint8_t *rom, size_t size, unsigned font, ArchiveFont *f)
{
    enum { FONT_TABLE_WORD = 2, CLUT_TABLE_WORD = 4, FONT_DATA_WORD = 6, CHAR_DATA_WORD = 18, FONT_RECORD_BYTES = 32 };
    if (size < (size_t)ARCHIVE + 84u) return false;
    const uint8_t *header = rom + ARCHIVE;
    const size_t room = size - ARCHIVE;
    size_t fonts_size, cluts_size, data_size, bits_size, bank = 0;
    const uint8_t *fonts = archive_block(header, room, FONT_TABLE_WORD, &fonts_size);
    const uint8_t *cluts = archive_block(header, room, CLUT_TABLE_WORD, &cluts_size);
    const uint8_t *data = archive_block(header, room, FONT_DATA_WORD, &data_size);
    const uint8_t *bits = archive_block(header, room, CHAR_DATA_WORD, &bits_size);
    if (!fonts || fonts_size / FONT_RECORD_BYTES <= font) return false;
    if (!cluts || !data || !bits) return false;
    if (!banks_before(fonts, font, FONT_RECORD_BYTES, &bank)) return false;
    const uint8_t *record = fonts + (size_t)font * FONT_RECORD_BYTES;
    *f = (ArchiveFont){.bits = bits, .bits_size = bits_size, .colours = be16s(record + 8), .vertical_offset = be16s(record + 10),
                       .line_height = be16s(record + 12), .bank_count = be16s(record + 14), .letter_spacing = be16s(record + 16)};
    f->palette_stride = (size_t)((f->colours * 2 + 7) & ~7);
    const size_t glyphs = be32(record + 20);
    f->glyphs = data + (glyphs > data_size ? 0 : glyphs);
    if (!font_numbers_ok(f)) return false;
    if (glyphs > data_size || (size_t)GLYPHS * GLYPH_BYTES > data_size - glyphs) return false;
    if ((bank + 1u) * 4u > cluts_size) return false;
    const size_t palettes = be32(cluts + bank * 4u);
    f->palettes = bits + (palettes > bits_size ? 0 : palettes);
    return palettes <= bits_size && (size_t)f->bank_count * f->palette_stride <= bits_size - palettes;
}

/**
 * Reads one glyph.
 * @param f The font.
 * @param index The glyph.
 * @return The glyph, of no width or no height for one that draws nothing.
 */
static Glyph read_glyph(const ArchiveFont *f, int index)
{
    const uint8_t *g = f->glyphs + index * GLYPH_BYTES;
    const int pitch = (int)(int8_t)g[6];
    return (Glyph){(int)(int8_t)g[4], (int)(int8_t)g[5], pitch, be32(g), (size_t)pitch / 2u};
}

/** The glyphs our Ù is built of, and its own place, which the cartridges eu-x and de leave empty. */
enum { PLAIN_A = 'A' - ' ', PLAIN_U = 'U' - ' ', GRAVE_A = 'f' - ' ', GRAVE_U = (int)COM_SLOT_U_GRAVE - ' ' };

/**
 * Reads the signed rows a glyph starts below the line, which are below zero.
 * @param f The font.
 * @param index The glyph.
 * @return The rows.
 */
static int glyph_drop(const ArchiveFont *f, int index)
{
    return (int8_t)f->glyphs[index * GLYPH_BYTES + 7];
}

/**
 * Measures the accent of À over its A. Italian needs Ù and no cartridge font has it, so a font with an À gets one: its U under that accent.
 * @param f The font.
 * @return The rows of the accent and the gap under it, or 0 for a font without À or with a glyph of its own in the place.
 */
static int grave_rows(const ArchiveFont *f)
{
    const Glyph plain = read_glyph(f, PLAIN_A), grave = read_glyph(f, GRAVE_A), under = read_glyph(f, PLAIN_U);
    const int rows = grave.height - plain.height;
    const bool free_place = read_glyph(f, GRAVE_U).width <= 0;
    const bool same_wide = plain.width > 0 && grave.width == plain.width;
    const bool above = rows > 0 && glyph_drop(f, GRAVE_A) == glyph_drop(f, PLAIN_A) - rows;
    const bool letter = under.width > 0 && under.height > 0;
    const bool builds = same_wide && above && letter;
    return builds && free_place ? rows : 0;
}

/**
 * Checks that the bitmap of a glyph that draws something lies in the archive.
 * @param f The font.
 * @param g The glyph.
 * @return True when it does.
 */
static bool glyph_ok(const ArchiveFont *f, const Glyph *g)
{
    if (g->pitch < g->width || g->stride == 0) return false;
    if (g->bitmap > f->bits_size || (size_t)g->height * g->stride > f->bits_size - g->bitmap) return false;
    /* an odd width makes the last row's last pixel one byte past height strides */
    return (size_t)(g->height - 1) * g->stride + ((size_t)g->width + 1u) / 2u <= f->bits_size - g->bitmap;
}

/**
 * Stores a little endian halfword.
 * @param p Two writable bytes.
 * @param value The value.
 */
static void put_le16(uint8_t *p, int value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)((unsigned)value >> 8);
}

/**
 * Checks every glyph, finds the cell that holds the largest and fills the metrics file.
 * @param f The font, its cell set here.
 * @param metrics Receives the file.
 * @return True when every glyph reads and the atlas is one the PNG writer takes.
 */
static bool measure_font(ArchiveFont *f, uint8_t metrics[FONT_METRICS_BYTES])
{
    f->cell = (f->line_height + 3) & ~3;
    for (int i = 0; i < GLYPHS; ++i) {
        const Glyph g = read_glyph(f, i);
        metrics[i] = f->glyphs[i * GLYPH_BYTES + 4];
        metrics[GLYPHS + i] = f->glyphs[i * GLYPH_BYTES + 7];
        if (g.width <= 0 || g.height <= 0) continue;
        if (!glyph_ok(f, &g)) return false;
        const int need = ((g.width > g.height ? g.width : g.height) + 3) & ~3;
        if (need > f->cell) f->cell = need;
    }
    f->grave_rows = grave_rows(f);
    if (f->grave_rows) {
        const Glyph under = read_glyph(f, PLAIN_U);
        const int need = ((under.height + f->grave_rows) + 3) & ~3;
        metrics[GRAVE_U] = (uint8_t)under.width;
        metrics[GLYPHS + GRAVE_U] = (uint8_t)(glyph_drop(f, PLAIN_U) - f->grave_rows);
        if (need > f->cell) f->cell = need;
    }
    put_le16(metrics + 192, f->letter_spacing);
    put_le16(metrics + 194, f->line_height);
    put_le16(metrics + 196, f->vertical_offset);
    put_le16(metrics + 198, f->bank_count);
    return f->cell <= INST_PNG_MAX_SIDE / ATLAS_COLUMNS;
}

/** Where the rows of a glyph go in the atlas. */
typedef struct {
    int index;      /* the cell */
    int left, top;  /* the corner of the glyph in the cell */
    int wide, rows; /* the columns of the cell the glyph may ink, and the rows of it to draw */
} Spot;

/**
 * Draws rows of a glyph into a cell of a bank's atlas. A 4 bit index of 0 stays clear.
 * @param f The font.
 * @param g The glyph.
 * @param spot Where they go.
 * @param palette The bank's palette.
 * @param atlas The atlas.
 * @return 0 on success, -1 with errno EILSEQ for an index past the palette, which is a malformed bitmap, never a guess.
 */
static int draw_rows(const ArchiveFont *f, const Glyph *g, const Spot *spot, const uint8_t *palette, const Picture *atlas)
{
    const size_t cx = (size_t)(spot->index % ATLAS_COLUMNS) * (size_t)f->cell, cy = (size_t)(spot->index / ATLAS_COLUMNS) * (size_t)f->cell;
    for (int row = 0; row < spot->rows; ++row) {
        for (int col = 0; col < g->width; ++col) {
            const uint8_t byte = f->bits[g->bitmap + (size_t)row * g->stride + (size_t)(col / 2)];
            const unsigned nib = (col & 1) ? (byte & 0x0Fu) : (byte >> 4);
            const int x = spot->left + col;
            if (nib == 0) continue;
            if (nib >= (unsigned)f->colours) return malformed();
            if (x < 0 || x >= spot->wide) continue;
            colour_5551(palette + 2u * nib, atlas->rgba + ((cy + (size_t)(spot->top + row)) * atlas->width + cx + (size_t)x) * 4u);
        }
    }
    return 0;
}

/**
 * Draws one glyph into its cell of a bank's atlas, our Ù as the accent of À with its middle over a U.
 * @param f The font.
 * @param index The glyph.
 * @param palette The bank's palette.
 * @param atlas The atlas.
 * @return 0 on success, -1 with errno EILSEQ for a malformed bitmap.
 */
static int draw_glyph(const ArchiveFont *f, int index, const uint8_t *palette, const Picture *atlas)
{
    if (index == GRAVE_U && f->grave_rows) {
        const Glyph grave = read_glyph(f, GRAVE_A), under = read_glyph(f, PLAIN_U);
        const Spot accent = {index, (under.width - grave.width) / 2, 0, under.width, f->grave_rows};
        const Spot letter = {index, 0, f->grave_rows, under.width, under.height};
        return draw_rows(f, &grave, &accent, palette, atlas) || draw_rows(f, &under, &letter, palette, atlas) ? -1 : 0;
    }
    const Glyph g = read_glyph(f, index);
    if (g.width <= 0 || g.height <= 0) return 0;
    return draw_rows(f, &g, &(Spot){index, 0, 0, g.width, g.height}, palette, atlas);
}

/**
 * Writes the atlas of one style bank.
 * @param f The font.
 * @param font Its number.
 * @param bank The bank.
 * @param stage The staging folder.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int export_bank(const ArchiveFont *f, unsigned font, unsigned bank, const char *stage, InstWriteFile write)
{
    char pack_path[256], path[4096];
    Picture atlas = {.width = (uint32_t)(ATLAS_COLUMNS * f->cell), .height = (uint32_t)(ATLAS_ROWS * f->cell)};
    atlas.rgba = calloc((size_t)atlas.width * atlas.height * 4u, 1u);
    if (!atlas.rgba) {
        errno = ENOMEM;
        return -1;
    }
    int bad = 0;
    for (int i = 0; !bad && i < GLYPHS; ++i) bad = draw_glyph(f, i, f->palettes + bank * f->palette_stride, &atlas);
    if (!bad) bad = inst_images_font_path(pack_path, sizeof pack_path, font, bank) || join(path, stage, pack_path);
    if (!bad) bad = write_picture(path, &atlas, write);
    free(atlas.rgba);
    return bad ? -1 : 0;
}

/* Exports one archive font as one 16 by 6 atlas per style bank and a metrics file. The cell is the font's lineHeight
 * rounded up to a multiple of 4, grown only when a glyph needs more. A glyph bitmap is 4 bit indexed: the nibble picks an
 * entry of the bank's own palette (RGBA5551 at the bank's palette block of the palette table), which gives the colour and,
 * by its bit 0, an alpha of 255 or 0. Index 0 stays clear. The highlight and disabled banks are the archive's. Both fonts
 * follow this rule. Each glyph sits left aligned at the top
 * of its cell and the runtime draws it at its baseline offset. A font with the accented capitals gets our Ù in the empty place of
 * its y. The metrics file holds 96 signed widths, 96 signed
 * baseline offsets, then letterSpacing, lineHeight, verticalOffset and bitmapCount as little endian 16 bit values.
 * The record's halfword at 8 is the palette colour count (the archive's glyphWidth), at 10 the vertical offset, at 12 the
 * line height, at 14 the bank count and at 16 the letter spacing. Any malformed record, a missing palette or a bitmap
 * outside the archive is EILSEQ: nothing is skipped quietly. */
static int export_archive_font(unsigned font, const char *stage, const uint8_t *rom, size_t size,
                               InstWriteFile write)
{
    ArchiveFont f;
    uint8_t metrics[FONT_METRICS_BYTES];
    char fonts_dir[4096], data_dir[4096], path[4096], metrics_path[64];
    if (!archive_font(rom, size, font, &f) || !measure_font(&f, metrics)) return malformed();
    if (join(fonts_dir, stage, "fonts") || join(data_dir, stage, "data")) return -1;
    if (make_dir(fonts_dir) || make_dir(data_dir)) return -1;
    for (int bank = 0; bank < f.bank_count; ++bank)
        if (export_bank(&f, font, (unsigned)bank, stage, write)) return -1;
    if (inst_images_font_metrics_path(metrics_path, sizeof metrics_path, font) || join(path, stage, metrics_path)) return -1;
    return write(path, metrics, sizeof metrics) ? -1 : 0;
}

int inst_images_export_archive_font(const char *stage, const uint8_t *rom, size_t size, unsigned font, InstWriteFile write)
{
    if (!stage || !rom || !write) {
        errno = EINVAL;
        return -1;
    }
    return export_archive_font(font, stage, rom, size, write);
}

/** The pictures of the title screen. */
typedef struct {
    Picture splash, rock, inset, logo;
} Title;

/**
 * Decodes the splash, the rock and the rock's inset and lifts the logo off them.
 * @param rom The ROM.
 * @param size Its length.
 * @param t Receives the pictures, their pixels freed by the caller in any case.
 * @return 0 on success, -1 with errno set.
 */
static int decode_title(const uint8_t *rom, size_t size, Title *t)
{
    int w = 0, h = 0;
    t->splash.rgba = inst_title_decode(rom, size, &w, &h);
    if (!t->splash.rgba) return malformed();
    t->splash.width = (uint32_t)w;
    t->splash.height = (uint32_t)h;
    t->rock.rgba = inst_images_archive_texture(rom, size, ROCK_RECORD, &t->rock.width, &t->rock.height);
    if (!t->rock.rgba) return malformed();
    t->inset.rgba = inst_images_archive_texture(rom, size, ROCK_INSET_RECORD, &t->inset.width, &t->inset.height);
    if (!t->inset.rgba) return malformed();
    errno = EILSEQ; /* pictures too small for the logo's box hold no title */
    lift_title_logo(&t->splash, &t->rock, &t->inset, &t->logo);
    return t->logo.rgba ? 0 : -1;
}

/**
 * Writes the logo, the rock and the rock's inset.
 * @param dir The images/ui folder.
 * @param t The pictures.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int write_title(const char *dir, const Title *t, InstWriteFile write)
{
    char path[4096];
    if (join(path, dir, "logo.png") || write_picture(path, &t->logo, write)) return -1;
    if (join(path, dir, "rock.png") || write_picture(path, &t->rock, write)) return -1;
    return join(path, dir, "rock_inset.png") || write_picture(path, &t->inset, write) ? -1 : 0;
}

int inst_images_export_boot(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write)
{
    char dir[4096];
    if (!stage || !rom || !write) return invalid();
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    Title title = {0};
    size_t fonts = 0;
    int bad = decode_title(rom, size, &title) || write_title(dir, &title, write) || inst_images_font_count(rom, size, &fonts);
    for (size_t font = 0; !bad && font < fonts; ++font)
        bad = inst_images_export_archive_font(stage, rom, size, (unsigned)font, write);
    free(title.logo.rgba);
    free(title.splash.rgba);
    free(title.rock.rgba);
    free(title.inset.rgba);
    return bad ? -1 : 0;
}

int inst_images_glyph_trim(const uint8_t *rgba, int width, int height, int *first)
{
    int low = width, high = -1;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
            if (rgba[((size_t)y * (size_t)width + (size_t)x) * 4 + 3]) {
                if (x < low) low = x;
                if (x > high) high = x;
            }
    if (high < 0) {
        *first = 0;
        return 0;
    }
    *first = low;
    return high - low + 1;
}

/* The font sprite of the world's sprite group and the HUD banner atlas: 16 by 6 cells of 24 pixels, characters 32 to 127. */
enum { FONT_SPRITE_ID = 2, FONT_COLUMNS = 16, FONT_ROWS = 6, FONT_FIRST = 32, FONT_CELL = 24, FONT_PAIRS = 117 };

/* The game's character to glyph pairs (g_hudPrimaryByteLookupSource): each pair is a character code and the glyph frame
 * of the font sprite that draws it. A later pair for the same character replaces an earlier one, as the game builds its
 * table. Lower case letters share the glyphs of the capitals. */
static const uint8_t k_font_pairs[FONT_PAIRS][2] = {
    {95, 0},   {65, 1},   {66, 2},   {67, 3},   {68, 4},   {69, 5},   {70, 6},   {71, 7},   {72, 8},   {73, 9},
    {74, 10},  {75, 11},  {76, 12},  {77, 13},  {78, 14},  {79, 15},  {80, 16},  {81, 17},  {82, 18},  {83, 19},
    {84, 20},  {85, 21},  {86, 22},  {87, 23},  {88, 24},  {89, 25},  {90, 26},  {97, 1},   {98, 2},   {99, 3},
    {100, 4},  {101, 5},  {102, 6},  {103, 7},  {104, 8},  {105, 9},  {106, 10}, {107, 11}, {108, 12}, {109, 13},
    {110, 14}, {111, 15}, {112, 16}, {113, 17}, {114, 18}, {115, 19}, {116, 20}, {117, 21}, {118, 22}, {119, 23},
    {120, 24}, {121, 25}, {122, 26}, {48, 27},  {49, 28},  {50, 29},  {51, 30},  {52, 31},  {53, 32},  {54, 33},
    {55, 34},  {56, 35},  {57, 36},  {44, 37},  {126, 38}, {94, 39},  {46, 40},  {91, 41},  {93, 42},  {95, 43},
    {36, 44},  {5, 45},   {6, 46},   {7, 47},   {33, 48},  {64, 49},  {40, 50},  {41, 51},  {58, 52},  {61, 53},
    {35, 54},  {45, 55},  {43, 56},  {63, 57},  {39, 58},  {59, 59},  {47, 60},  {42, 61},  {38, 62},  {2, 63},
    {3, 64},   {223, 65}, {224, 66}, {225, 67}, {226, 68}, {228, 69}, {232, 70}, {233, 71}, {234, 72}, {235, 73},
    {236, 74}, {237, 75}, {238, 76}, {239, 77}, {242, 78}, {243, 79}, {244, 80}, {246, 81}, {249, 82}, {250, 83},
    {251, 84}, {252, 85}, {241, 86}, {231, 87}, {230, 88}, {191, 89}, {161, 90},
};

/* Renders a bold percent sign into a 24 by 24 glyph matching sprite 2's stroke weight and row span. */
static void synthesize_percent_glyph(uint8_t *rgba)
{
    const float r_out = 4.9f, r_in = 2.0f, bar_half = 1.95f;
    const float c0x = 6.0f, c0y = 6.0f, c1x = 16.0f, c1y = 17.0f;
    const float ax = 17.0f, ay = 2.0f, bx = 5.0f, by = 21.0f;
    const float dx = bx - ax, dy = by - ay, len2 = dx * dx + dy * dy;
    memset(rgba, 0, (size_t)FONT_CELL * (size_t)FONT_CELL * 4u);
    for (int y = 0; y < FONT_CELL; ++y) {
        for (int x = 0; x < FONT_CELL; ++x) {
            const float px = (float)x + 0.5f, py = (float)y + 0.5f;
            const float d0 = fabsf(hypotf(px - c0x, py - c0y) - 0.5f * (r_out + r_in)) - 0.5f * (r_out - r_in);
            const float d1 = fabsf(hypotf(px - c1x, py - c1y) - 0.5f * (r_out + r_in)) - 0.5f * (r_out - r_in);
            float t = ((px - ax) * dx + (py - ay) * dy) / len2;
            if (t < 0.0f) t = 0.0f;
            if (t > 1.0f) t = 1.0f;
            const float dbar = hypotf(px - (ax + t * dx), py - (ay + t * dy)) - bar_half;
            float d = d0 < d1 ? d0 : d1;
            if (dbar < d) d = dbar;
            float cov = 0.5f - d;
            if (cov <= 0.0f) continue;
            if (cov > 1.0f) cov = 1.0f;
            uint8_t *out = rgba + ((size_t)y * FONT_CELL + (size_t)x) * 4u;
            out[0] = out[1] = out[2] = 255;
            out[3] = (uint8_t)(cov * 255.0f + 0.5f);
        }
    }
}

/** Sprite 2, the bold menu font, built in memory: the atlas and the inked columns of each character 32 to 127. */
typedef struct InstFontCapture {
    uint8_t *rgba;      /* width by height RGBA pixels, owned by the caller (free) */
    uint32_t width, height;
    uint8_t widths[96];
} InstFontCapture;

/**
 * Finds the font sprite of the world's sprite group.
 * @param world The world slice.
 * @param size Its length.
 * @param owned Receives a buffer the caller frees, or nullptr.
 * @param block Receives the sprite's bundle.
 * @param block_size Receives its length.
 * @return 0 on success, -1 with errno EILSEQ for a slice with no font sprite.
 */
static int font_sprite(const uint8_t *world, size_t size, uint8_t **owned, const uint8_t **block, size_t *block_size)
{
    size_t count = 0;
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count)) return malformed();
    for (size_t i = 0; i < count; ++i) {
        *owned = nullptr;
        *block_size = 0;
        /* an empty entry holds no sprite */
        const bool there = !inst_world_sprite_block(world, size, i, owned, block, block_size) && *block_size >= 8;
        if (there && ((unsigned)(*block)[2] << 8 | (*block)[3]) == FONT_SPRITE_ID) return 0;
        free(*owned);
    }
    *owned = nullptr;
    return malformed();
}

/**
 * Draws a glyph left aligned in its character's cell after its clear columns are trimmed, and keeps the trimmed width.
 * @param font The atlas.
 * @param character The character, 32 to 127.
 * @param glyph The glyph, no larger than a cell.
 */
static void place_glyph(InstFontCapture *font, unsigned character, const Picture *glyph)
{
    const size_t cell = character - FONT_FIRST;
    const size_t cell_x = (cell % FONT_COLUMNS) * FONT_CELL, cell_y = (cell / FONT_COLUMNS) * FONT_CELL;
    int first = 0;
    const int inked = inst_images_glyph_trim(glyph->rgba, (int)glyph->width, (int)glyph->height, &first);
    font->widths[cell] = (uint8_t)inked;
    for (size_t y = 0; inked && y < glyph->height; ++y)
        memcpy(font->rgba + ((cell_y + y) * font->width + cell_x) * 4, glyph->rgba + (y * glyph->width + (size_t)first) * 4,
               (size_t)inked * 4);
}

/**
 * Draws every character of the font sprite, and a percent sign of the installer's own when the sprite has none.
 * @param font The atlas.
 * @param block The sprite's bundle.
 * @param block_size Its length.
 * @return 0 on success, -1 with errno EILSEQ for a glyph that does not read or does not fit its cell.
 */
static int draw_font(InstFontCapture *font, const uint8_t *block, size_t block_size)
{
    enum { NO_GLYPH = 0xff };
    uint8_t glyph_of[256];
    memset(glyph_of, NO_GLYPH, sizeof glyph_of);
    for (size_t i = 0; i < FONT_PAIRS; ++i) glyph_of[k_font_pairs[i][0]] = k_font_pairs[i][1];
    for (unsigned c = FONT_FIRST; c < FONT_FIRST + FONT_COLUMNS * FONT_ROWS; ++c) {
        if (glyph_of[c] == NO_GLYPH) continue;
        int gw = 0, gh = 0;
        uint8_t *pixels = inst_sprite_decode_bundle(block, block_size, glyph_of[c], &gw, &gh);
        if (!pixels || gw > FONT_CELL || gh > FONT_CELL) {
            free(pixels);
            return malformed();
        }
        const Picture glyph = {pixels, (uint32_t)gw, (uint32_t)gh};
        place_glyph(font, c, &glyph);
        free(pixels);
    }
    if (glyph_of['%'] == NO_GLYPH) {
        uint8_t pixels[FONT_CELL * FONT_CELL * 4];
        const Picture percent = {pixels, FONT_CELL, FONT_CELL};
        synthesize_percent_glyph(pixels);
        place_glyph(font, '%', &percent);
    }
    return 0;
}

/**
 * Builds Sprite 2 of the world's sprite group in memory, as inst_images_export_font writes it, with no file made.
 *
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param capture Receives the atlas and the widths. The caller frees capture->rgba.
 * @return 0 on success, -1 with errno set. A slice with no font sprite is EILSEQ.
 */
static int hud_font_build(const uint8_t *world, size_t size, InstFontCapture *capture)
{
    uint8_t *owned = nullptr;
    const uint8_t *block = nullptr;
    size_t block_size = 0;
    *capture = (InstFontCapture){.width = FONT_COLUMNS * FONT_CELL, .height = FONT_ROWS * FONT_CELL};
    if (font_sprite(world, size, &owned, &block, &block_size)) return -1;
    capture->rgba = calloc((size_t)capture->width * capture->height, 4);
    const int bad = !capture->rgba || draw_font(capture, block, block_size);
    free(owned);
    if (!bad) return 0;
    free(capture->rgba);
    return -1;
}

int inst_images_build_font(const uint8_t *world, size_t size, uint8_t **rgba, uint32_t *width, uint32_t *height,
                           uint8_t widths[96])
{
    const bool sized = width && height && widths;
    if (!world || !rgba || !sized) return invalid();
    InstFontCapture font;
    if (hud_font_build(world, size, &font)) return -1;
    *rgba = font.rgba;
    *width = font.width;
    *height = font.height;
    memcpy(widths, font.widths, sizeof font.widths);
    return 0;
}

int inst_images_export_font(const char *stage, const uint8_t *world, size_t size, InstWriteFile write)
{
    if (!stage || !world || !write) return invalid();
    char dir[4096], data_dir[4096], hud_path[4096], hud_widths_path[4096];
    if (join(dir, stage, INST_IMAGES_FONTS_DIR) || join(data_dir, stage, "data")) return -1;
    if (join(hud_path, dir, "hud_font.png") || join(hud_widths_path, stage, INST_IMAGES_HUD_FONT_WIDTHS)) return -1;
    InstFontCapture font;
    if (hud_font_build(world, size, &font)) return -1;
    const Picture atlas = {font.rgba, font.width, font.height};
    int bad = make_dir(dir) || make_dir(data_dir) || write_picture(hud_path, &atlas, write);
    if (!bad) bad = write(hud_widths_path, font.widths, sizeof font.widths);
    free(font.rgba);
    return bad ? -1 : 0;
}

/**
 * Renders one skin of the shared theme and writes it at the skin's pack path below the staging folder.
 * @param stage The staging folder.
 * @param theme The shared theme.
 * @param skin The skin.
 * @param width The width the pack needs.
 * @param height The height the pack needs.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
static int export_skin(const char *stage, const MwuiTheme *theme, MwuiSkin skin, int width, int height, InstWriteFile write)
{
    char path[4096];
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    if (!spec || !spec->pack_path) return malformed();
    if (spec->width != width || spec->height != height) return malformed();
    if (join(path, stage, spec->pack_path)) return -1;
    const size_t bytes = (size_t)width * (size_t)height * 4u;
    uint8_t *rgba = malloc(bytes);
    if (!rgba) return -1;
    const Picture picture = {rgba, (uint32_t)width, (uint32_t)height};
    const bool drawn = skin_pixels(theme, skin, picture.rgba, bytes) == bytes;
    const int result = drawn ? write_picture(path, &picture, write) : malformed();
    free(picture.rgba);
    return result;
}

/**
 * Renders every skin of the shared theme, each after MWUI_SKIN_NONE and before MWUI_SKIN_COUNT, at its pack path
 * and the width and height of its spec.
 * @param stage The staging folder, which already exists.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set.
 */
int inst_images_export_skins(const char *stage, InstWriteFile write)
{
    char dir[4096];
    if (!stage || !write) {
        errno = EINVAL;
        return -1;
    }
    const MwuiTheme *theme = mwui_theme_shared();
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    for (int skin = MWUI_SKIN_NONE + 1; skin < MWUI_SKIN_COUNT; skin++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        if (!spec) {
            errno = EILSEQ;
            return -1;
        }
        if (export_skin(stage, theme, (MwuiSkin)skin, spec->width, spec->height, write)) return -1;
    }
    return 0;
}
