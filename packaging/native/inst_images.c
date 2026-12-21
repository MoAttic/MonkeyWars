/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world texture export of inst_images.h. */
#include "packaging/native/inst_images.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "packaging/native/inst_png.h"
#include "packaging/native/inst_world.h"

/** A growing text buffer for the key index. */
typedef struct {
    char *text;
    size_t size, capacity;
} IndexText;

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
    if (inst_world_texture_rgba(copy, size, frame, palette, &image)) {
        errno = EILSEQ;
        return -1;
    }
    InstPng png = {.width = image.width, .height = image.height, .depth = 8, .type = INST_PNG_RGBA,
                   .stride = 4 * (size_t)image.width, .rows = image.rgba};
    uint8_t *bytes = nullptr;
    size_t bytes_size = 0;
    const int bad = inst_png_write(&png, &bytes, &bytes_size) || write(path, bytes, bytes_size);
    free(bytes);
    free(image.rgba);
    if (bad) return -1;
    ++*written;
    return 0;
}

/**
 * Writes every frame of one texture entry in every palette and colour mode and adds its index lines.
 * @param dir The images/world folder.
 * @param entry The entry's place in the texture group.
 * @param block The unpacked resource.
 * @param size Its length.
 * @param shape The resource's shape.
 * @param index The index text.
 * @param write The file writer.
 * @param written Counts the files written.
 * @return 0 on success, -1 with errno set.
 */
static int export_entry(const char *dir, size_t entry, const uint8_t *block, size_t size, const InstWorldTexture *shape,
                        IndexText *index, InstWriteFile write, size_t *written)
{
    char line[96];
    int result = -1;
    uint8_t *copy = malloc(size ? size : 1);
    if (!copy) return -1;
    memcpy(copy, block, size);
    const bool paletted = inst_world_paletted(shape->format);
    const unsigned modes = !paletted ? 1u : shape->format == 3 ? 1u : INST_WORLD_COLOUR_MODES;
    for (size_t f = 0; f < shape->frames; ++f) {
        uint64_t frame_key;
        if (inst_world_texture_frame_key(block, size, f, &frame_key)) goto done;
        snprintf(line, sizeof line, "f %016llx %zu %zu\n", (unsigned long long)frame_key, entry, f);
        if (index_line(index, line)) goto done;
        if (!paletted) {
            if (write_image(dir, copy, size, f, 0, frame_key, 0, write, written)) goto done;
            continue;
        }
        for (size_t p = 0; p < shape->palettes; ++p) {
            const uint8_t *source;
            size_t palette_size;
            if (inst_world_texture_palette(block, size, p, &source, &palette_size)) goto done;
            const size_t at = (size_t)(source - block);
            for (unsigned mode = 0; mode < modes; ++mode) {
                memcpy(copy + at, source, palette_size);
                recolour(copy + at, palette_size, mode);
                const uint64_t palette_key = inst_world_palette_key(copy + at, palette_size);
                if (write_image(dir, copy, size, f, p, frame_key, palette_key, write, written)) goto done;
                if (f == 0) {
                    snprintf(line, sizeof line, "p %016llx %zu %zu %u %zu %016llx\n", (unsigned long long)palette_key,
                             entry, p, mode, palette_size,
                             (unsigned long long)inst_world_key(INST_WORLD_KEY_SEED, copy + at, palette_size));
                    if (index_line(index, line)) goto done;
                }
            }
            memcpy(copy + at, source, palette_size);
        }
    }
    result = 0;
done:
    free(copy);
    return result;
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
int inst_images_export(const char *stage, const uint8_t *world, size_t size, InstWriteFile write, size_t *written)
{
    char top[4096], dir[4096], path[4096];
    IndexText index = {0};
    size_t local = 0, skipped = 0;
    if (!written) written = &local;
    *written = 0;
    if (!stage || !world || !write || size < 4u * (INST_WORLD_GROUP_TEXTURES + 3u)) {
        errno = EINVAL;
        return -1;
    }
    const size_t start = be32(world + 4 * (INST_WORLD_GROUP_TEXTURES + 1)), end = be32(world + 4 * (INST_WORLD_GROUP_TEXTURES + 2));
    if (start > size || size - start < 8 || end > size || end < start) {
        errno = EILSEQ;
        return -1;
    }
    const size_t count = be32(world + start);
    if (!count || count > (size - start - 8) / 4) {
        errno = EILSEQ;
        return -1;
    }
    if (snprintf(top, sizeof top, "%s/images", stage) >= (int)sizeof top ||
        snprintf(dir, sizeof dir, "%s/" INST_IMAGES_DIR, stage) >= (int)sizeof dir ||
        snprintf(path, sizeof path, "%s/" INST_IMAGES_INDEX, dir) >= (int)sizeof path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(top) || make_dir(dir)) return -1;
    int result = -1;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned = nullptr;
        const uint8_t *block;
        size_t block_size = 0;
        InstWorldTexture shape;
        if (inst_world_texture_block(world, size, i, &owned, &block, &block_size) ||
            inst_world_texture_shape(block, block_size, &shape) || (inst_world_paletted(shape.format) && !shape.palettes)) {
            free(owned);
            ++skipped; /* an entry with no bytes or no texture shape has no file: the loader reports it by key */
            continue;
        }
        const int bad = export_entry(dir, i, block, block_size, &shape, &index, write, written);
        free(owned);
        if (bad) goto done;
    }
    if (skipped) fprintf(stderr, "import: %zu of %zu world texture entries hold no readable texture\n", skipped, count);
    if (!*written) {
        errno = EILSEQ;
        goto done;
    }
    result = write(path, (const uint8_t *)(index.text ? index.text : ""), index.size);
done:
    free(index.text);
    return result;
}
