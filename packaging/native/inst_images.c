/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world texture export of inst_images.h. */
#include "packaging/native/inst_images.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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
    int bad = inst_png_write(&png, &bytes, &bytes_size);
    if (bad) errno = ENOMEM;
    if (!bad && write(path, bytes, bytes_size)) {
        if (errno == EEXIST) {
            free(bytes);
            free(image.rgba);
            return 0;
        }
        bad = -1;
    }
    free(bytes);
    free(image.rgba);
    if (bad) return -1;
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
    const unsigned modes = inst_images_modes(shape->format);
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
                             (unsigned long long)Com_Fnv64Bytes(COM_FNV64_OFFSET, copy + at, palette_size));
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
    size_t local = 0;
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
    if (snprintf(top, sizeof top, "%s/textures", stage) >= (int)sizeof top ||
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
            fprintf(stderr, "import: world texture entry %zu of %zu holds no readable texture\n", i, count);
            errno = EILSEQ;
            goto done;
        }
        const int bad = export_entry(dir, i, block, block_size, &shape, &index, write, written);
        free(owned);
        if (bad) goto done;
    }
    if (!*written) {
        errno = EILSEQ;
        goto done;
    }
    result = write(path, (const uint8_t *)(index.text ? index.text : ""), index.size);
done:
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
 * Writes an RGBA picture as one PNG file.
 * @param path The file path.
 * @param width Pixels in a row.
 * @param height Rows.
 * @param rgba The pixels, 4 bytes each.
 * @param write The file writer.
 * @return 0 on success, -1 with errno set.
 */
static int write_rgba(const char *path, uint32_t width, uint32_t height, uint8_t *rgba, InstWriteFile write)
{
    InstPng png = {.width = width, .height = height, .depth = 8, .type = INST_PNG_RGBA, .stride = 4 * (size_t)width,
                   .rows = rgba};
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
 * Reads a signed big endian 16 bit word.
 * @param p Two readable bytes.
 * @return The word.
 */
static int be16s(const uint8_t *p)
{
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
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
    if (size < (size_t)ARCHIVE + 4u * (IMAGES_WORD + 1u)) return nullptr;
    const uint8_t *header = rom + ARCHIVE;
    const size_t table = be32(header + 4 * TABLE_WORD), end = be32(header + 4 * TABLE_END_WORD),
                 images = be32(header + 4 * IMAGES_WORD), room_total = size - ARCHIVE;
    if (end < table || end > room_total || index >= (end - table) / RECORD_BYTES || images >= room_total) return nullptr;
    const uint8_t *record = header + table + index * RECORD_BYTES;
    const int bits = be16s(record + 8), w = be16s(record + 10), h = be16s(record + 12), colours = be16s(record + 14);
    const size_t image = be32(record + 20), palette = be32(record + 24), room = room_total - images;
    const size_t stride = (size_t)((w + 7) & ~7);
    if (bits != 8 || w < 16 || h < 16 || w > INST_TITLE_MAX || h > INST_TITLE_MAX || colours < 1 || colours > 256 ||
        image > room || stride * (size_t)h > room - image || palette > room || 2u * (size_t)colours > room - palette)
        return nullptr;
    uint8_t *out = malloc((size_t)w * (size_t)h * 4);
    if (!out) return nullptr;
    uint8_t colour[256][4] = {{0}};
    for (int i = 0; i < colours; ++i) {
        const unsigned word = (unsigned)be16s(header + images + palette + 2u * (unsigned)i) & 0xffffu;
        colour[i][0] = (uint8_t)((word >> 11 & 31) * 255 / 31);
        colour[i][1] = (uint8_t)((word >> 6 & 31) * 255 / 31);
        colour[i][2] = (uint8_t)((word >> 1 & 31) * 255 / 31);
        colour[i][3] = word & 1 ? 255 : 0;
    }
    for (int y = 0; y < h; ++y) {
        const uint8_t *src_row = header + images + image + (size_t)y * stride;
        uint8_t *dst_row = out + (size_t)y * (size_t)w * 4u;
        for (int x = 0; x < w; ++x) {
            const uint8_t pixel = src_row[x];
            if (pixel >= colours) {
                free(out);
                return nullptr;
            }
            memcpy(dst_row + 4 * x, colour[pixel], 4);
        }
    }
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    return out;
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
    char dir[4096], path[4096];
    size_t count = 0, local = 0;
    if (!written) written = &local;
    *written = 0;
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count) || !count) {
        errno = EILSEQ;
        return -1;
    }
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned = nullptr;
        const uint8_t *block;
        size_t block_size = 0;
        InstWorldSpriteFiles files;
        const int unreadable = inst_world_sprite_block(world, size, i, &owned, &block, &block_size) ||
                               inst_world_sprite_export(block, block_size, &files);
        free(owned);
        if (unreadable) {
            errno = EILSEQ;
            return -1;
        }
        int result = 0;
        if (files.id != WHOOSH_SPRITE_ID) {
            inst_world_sprite_files_free(&files);
            continue;
        }
        if (files.frames != WHOOSH_FRAMES) {
            errno = EILSEQ;
            result = -1;
        }
        for (size_t k = 0; !result && k < files.frames; ++k) {
            char name[64];
            if (inst_images_sprite_path(name, sizeof name, i, files.id, k) ||
                snprintf(path, sizeof path, "%s/%s", stage, name) >= (int)sizeof path) {
                errno = ENAMETOOLONG;
                result = -1;
            } else if (write(path, files.file[k].data, files.file[k].size)) {
                result = -1;
            } else {
                ++*written;
            }
        }
        inst_world_sprite_files_free(&files);
        return result;
    }
    errno = EILSEQ;
    return -1;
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
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count) || !count) {
        errno = EILSEQ;
        return -1;
    }
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned = nullptr;
        const uint8_t *block;
        size_t block_size = 0;
        InstWorldSpriteFiles files;
        const int unreadable = inst_world_sprite_block(world, size, i, &owned, &block, &block_size) ||
                               inst_world_sprite_export(block, block_size, &files);
        free(owned);
        if (unreadable) {
            fprintf(stderr, "import: sprite bundle %zu of %zu does not read\n", i, count);
            errno = EILSEQ;
            return -1;
        }
        int result = 0;
        for (size_t k = 0; !result && files.id != WHOOSH_SPRITE_ID && k < files.frames; ++k) {
            char name[64], path[4096];
            if (inst_images_sprite_path(name, sizeof name, i, files.id, k) ||
                snprintf(path, sizeof path, "%s/%s", stage, name) >= (int)sizeof path) {
                errno = ENAMETOOLONG;
                result = -1;
            } else if (write(path, files.file[k].data, files.file[k].size)) {
                result = -1;
            } else {
                ++*written;
            }
        }
        inst_world_sprite_files_free(&files);
        if (result) return -1;
    }
    return 0;
}

/**
 * Lifts the TUROK RAGE WARS title logo and its baked drop shadow out of the 284x222 precomposed splash against the
 * aligned 284x183 rock plugged with its 67x73 inset at (18, 110). Matches the 1.0 kTitleLogoBox (31..249, 43..139) and
 * kTitleLogoRingTaps (6, 12, 260, 268) so images/ui/logo.png is a clean transparent sprite over any aspect ratio.
 * @param splash Decoded 284x222 RGBA splash.
 * @param sw Splash width.
 * @param sh Splash height.
 * @param rock Decoded 284x183 RGBA rock.
 * @param rw Rock width.
 * @param rh Rock height.
 * @param inset Decoded 67x73 RGBA rock inset.
 * @param iw Inset width.
 * @param ih Inset height.
 * @param out_w Receives lifted logo width.
 * @param out_h Receives lifted logo height.
 * @return Malloc'd RGBA buffer, or nullptr when the inputs are smaller than the cartridge art or memory is gone.
 */
static uint8_t *lift_title_logo(const uint8_t *splash, int sw, int sh, const uint8_t *rock, uint32_t rw, uint32_t rh,
                                const uint8_t *inset, uint32_t iw, uint32_t ih, uint32_t *out_w, uint32_t *out_h)
{
    enum {
        ART_TOP = 11,
        INSET_X = 18,
        INSET_Y = 110,
        BOX_X0 = 31,
        BOX_Y0 = 50,
        BOX_X1 = 249,
        BOX_Y1 = 146,
    };
    static const uint32_t k_taps[4] = {6, 12, 260, 268};
    if (sw < 284 || sh < ART_TOP + BOX_Y1 || rw < 284 || rh < BOX_Y1)
        return nullptr;
    uint8_t *clean = malloc((size_t)rw * (size_t)rh * 4u);
    if (!clean)
        return nullptr;
    memcpy(clean, rock, (size_t)rw * (size_t)rh * 4u);
    if (inset && INSET_X + iw <= rw && INSET_Y + ih <= rh) {
        for (uint32_t y = 0; y < ih; ++y) {
            for (uint32_t x = 0; x < iw; ++x) {
                const uint8_t *sp = inset + ((size_t)y * iw + x) * 4u;
                uint8_t *dp = clean + ((size_t)(INSET_Y + y) * rw + (INSET_X + x)) * 4u;
                if (sp[3])
                    memcpy(dp, sp, 4u);
            }
        }
    }
    const uint32_t lw = BOX_X1 - BOX_X0, lh = BOX_Y1 - BOX_Y0;
    uint8_t *out = calloc((size_t)lw * (size_t)lh, 4u);
    if (!out) {
        free(clean);
        return nullptr;
    }
    for (uint32_t y = BOX_Y0; y < BOX_Y1; ++y) {
        const uint32_t sy = y + ART_TOP;
        float lit = 0.0f, bare = 0.0f;
        for (int t = 0; t < 4; ++t) {
            const uint8_t *fp = splash + ((size_t)sy * (size_t)sw + k_taps[t]) * 4u;
            const uint8_t *rp = clean + ((size_t)y * rw + k_taps[t]) * 4u;
            lit += (0.299f * fp[0] + 0.587f * fp[1] + 0.114f * fp[2]) / 255.0f;
            bare += (0.299f * rp[0] + 0.587f * rp[1] + 0.114f * rp[2]) / 255.0f;
        }
        float ring = bare > 1e-3f ? lit / bare : 1.0f;
        if (ring < 0.0f) ring = 0.0f;
        if (ring > 1.0f) ring = 1.0f;
        for (uint32_t x = BOX_X0; x < BOX_X1; ++x) {
            const uint8_t *fp = splash + ((size_t)sy * (size_t)sw + x) * 4u;
            const uint8_t *rp = clean + ((size_t)y * rw + x) * 4u;
            const float fr = fp[0] / 255.0f, fg = fp[1] / 255.0f, fb = fp[2] / 255.0f;
            const float gr = (rp[0] / 255.0f) * ring, gg = (rp[1] / 255.0f) * ring, gb = (rp[2] / 255.0f) * ring;
            const float dr = fr - gr, dg = fg - gg, db = fb - gb;
            const float dist = sqrtf(dr * dr + dg * dg + db * db) * 255.0f;
            float a = (dist - 18.0f) / 26.0f;
            if (a < 0.0f) a = 0.0f;
            if (a > 1.0f) a = 1.0f;
            const float lr = 0.299f * gr + 0.587f * gg + 0.114f * gb;
            const float lf = 0.299f * fr + 0.587f * fg + 0.114f * fb;
            uint8_t *dp = out + ((size_t)(y - BOX_Y0) * lw + (x - BOX_X0)) * 4u;
            if (fr <= gr + 6.0f / 255.0f && fg <= gg + 6.0f / 255.0f && fb <= gb + 6.0f / 255.0f &&
                lr > 20.0f / 255.0f) {
                float sa = (1.0f - lf / lr) * a;
                if (sa < 0.0f) sa = 0.0f;
                if (sa > 1.0f) sa = 1.0f;
                dp[0] = dp[1] = dp[2] = 0;
                dp[3] = (uint8_t)lroundf(sa * 255.0f);
            } else {
                dp[0] = fp[0];
                dp[1] = fp[1];
                dp[2] = fp[2];
                dp[3] = (uint8_t)lroundf(a * 255.0f);
            }
        }
    }
    free(clean);
    *out_w = lw;
    *out_h = lh;
    return out;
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

/* Exports one archive font as one 16 by 6 atlas per style bank and a metrics file. The cell is the font's lineHeight
 * rounded up to a multiple of 4, grown only when a glyph needs more. A glyph bitmap is 4 bit indexed: the nibble picks an
 * entry of the bank's own palette (RGBA5551 at the bank's palette block of the palette table), which gives the colour and,
 * by its bit 0, an alpha of 255 or 0. Index 0 stays clear. The highlight and disabled banks are the archive's. Both fonts
 * follow this rule. Each glyph sits left aligned at the top
 * of its cell and the runtime draws it at its baseline offset. The metrics file holds 96 signed widths, 96 signed
 * baseline offsets, then letterSpacing, lineHeight, verticalOffset and bitmapCount as little endian 16 bit values.
 * The record's halfword at 8 is the palette colour count (the archive's glyphWidth), at 10 the vertical offset, at 12 the
 * line height, at 14 the bank count and at 16 the letter spacing. Any malformed record, a missing palette or a bitmap
 * outside the archive is EILSEQ: nothing is skipped quietly. */
static int export_archive_font(unsigned font, const char *stage, const uint8_t *rom, size_t size,
                               InstWriteFile write)
{
    enum {
        FONT_TABLE_WORD = 2,
        FONT_TABLE_LEN_WORD = 3,
        CLUT_TABLE_WORD = 4,
        CLUT_TABLE_LEN_WORD = 5,
        FONT_DATA_WORD = 6,
        FONT_DATA_LEN_WORD = 7,
        CHAR_DATA_WORD = 18,
        CHAR_DATA_LEN_WORD = 19,
        FONT_RECORD_BYTES = 32,
        COLS = 16,
        ROWS = 6,
    };
    if (size < (size_t)ARCHIVE + 84u) {
        errno = EILSEQ;
        return -1;
    }
    const uint8_t *hdr = rom + ARCHIVE;
    const size_t room = size - ARCHIVE;
    const size_t ftable = be32(hdr + 4u * FONT_TABLE_WORD);
    const size_t ftable_len = be32(hdr + 4u * FONT_TABLE_LEN_WORD);
    const size_t ctable = be32(hdr + 4u * CLUT_TABLE_WORD);
    const size_t ctable_len = be32(hdr + 4u * CLUT_TABLE_LEN_WORD);
    const size_t fdata = be32(hdr + 4u * FONT_DATA_WORD);
    const size_t fdata_len = be32(hdr + 4u * FONT_DATA_LEN_WORD);
    const size_t cdata = be32(hdr + 4u * CHAR_DATA_WORD);
    const size_t cdata_len = be32(hdr + 4u * CHAR_DATA_LEN_WORD);
    if (ftable_len / FONT_RECORD_BYTES <= font || ftable > room || ftable_len > room - ftable ||
        ctable > room || ctable_len > room - ctable || fdata > room || fdata_len > room - fdata || cdata > room ||
        cdata_len > room - cdata) {
        errno = EILSEQ;
        return -1;
    }
    /* The palette table holds one offset a bank, in font order. */
    size_t clut_base = 0;
    for (unsigned f = 0; f < font; ++f) {
        const int count = be16s(hdr + ftable + f * FONT_RECORD_BYTES + 14);
        if (count < 0 || count > FONT_BANKS_MAX) {
            errno = EILSEQ;
            return -1;
        }
        clut_base += (size_t)count;
    }
    const uint8_t *frec = hdr + ftable + (size_t)font * FONT_RECORD_BYTES;
    const int colours = be16s(frec + 8), vertical_offset = be16s(frec + 10), line_height = be16s(frec + 12),
              bank_count = be16s(frec + 14), letter_spacing = be16s(frec + 16);
    const size_t gtable = be32(frec + 20);
    const size_t palette_stride = (size_t)((colours * 2 + 7) & ~7);
    if (line_height <= 0 || bank_count < 1 || bank_count > FONT_BANKS_MAX || colours < 2 || colours > 256 ||
        gtable > fdata_len || 96u * 8u > fdata_len - gtable || (clut_base + 1u) * 4u > ctable_len) {
        errno = EILSEQ;
        return -1;
    }
    const size_t clut_off = be32(hdr + ctable + clut_base * 4u);
    if (clut_off > cdata_len || (size_t)bank_count * palette_stride > cdata_len - clut_off) {
        errno = EILSEQ;
        return -1;
    }

    const uint8_t *glyphs = hdr + fdata + gtable;
    const uint8_t *bits = hdr + cdata;
    uint8_t metrics[96 * 2 + 4 * 2];
    int cell = (line_height + 3) & ~3;
    for (int idx = 0; idx < 96; ++idx) {
        const uint8_t *g = glyphs + idx * 8;
        const int gw = (int)(int8_t)g[4], gh = (int)(int8_t)g[5], pw = (int)(int8_t)g[6];
        metrics[idx] = g[4];
        metrics[96 + idx] = g[7];
        if (gw <= 0 || gh <= 0) continue;
        const size_t bmap = be32(g);
        const size_t stride = (size_t)pw / 2u;
        /* an odd width makes the last row's last pixel one byte past gh strides */
        if (pw < gw || stride == 0 || bmap > cdata_len || (size_t)gh * stride > cdata_len - bmap ||
            (size_t)(gh - 1) * stride + ((size_t)gw + 1u) / 2u > cdata_len - bmap) {
            errno = EILSEQ;
            return -1;
        }
        const int need = ((gw > gh ? gw : gh) + 3) & ~3;
        if (need > cell) cell = need;
    }
    if (cell > INST_PNG_MAX_SIDE / COLS) { /* an atlas the PNG writer would refuse, so nothing is allocated for it */
        errno = EILSEQ;
        return -1;
    }
    metrics[192] = (uint8_t)letter_spacing;
    metrics[193] = (uint8_t)((unsigned)letter_spacing >> 8);
    metrics[194] = (uint8_t)line_height;
    metrics[195] = (uint8_t)((unsigned)line_height >> 8);
    metrics[196] = (uint8_t)vertical_offset;
    metrics[197] = (uint8_t)((unsigned)vertical_offset >> 8);
    metrics[198] = (uint8_t)bank_count;
    metrics[199] = (uint8_t)((unsigned)bank_count >> 8);

    const size_t atlas_w = (size_t)COLS * (size_t)cell, atlas_h = (size_t)ROWS * (size_t)cell;
    char fonts_dir[4096], data_dir[4096], path[4096];
    int bad = snprintf(fonts_dir, sizeof fonts_dir, "%s/fonts", stage) >= (int)sizeof fonts_dir ||
              snprintf(data_dir, sizeof data_dir, "%s/data", stage) >= (int)sizeof data_dir ||
              make_dir(fonts_dir) || make_dir(data_dir);
    for (int bank = 0; !bad && bank < bank_count; ++bank) {
        uint8_t *atlas = calloc(atlas_w * atlas_h * 4u, 1u);
        if (!atlas) {
            errno = ENOMEM;
            return -1;
        }
        const uint8_t *palette = bits + clut_off + (size_t)bank * palette_stride;
        for (int idx = 0; idx < 96; ++idx) {
            const uint8_t *g = glyphs + idx * 8;
            const int gw = (int)(int8_t)g[4], gh = (int)(int8_t)g[5], pw = (int)(int8_t)g[6];
            if (gw <= 0 || gh <= 0) continue;
            const size_t bmap = be32(g);
            const size_t stride = (size_t)pw / 2u;
            const size_t cx = (size_t)(idx % COLS) * (size_t)cell, cy = (size_t)(idx / COLS) * (size_t)cell;
            for (int row = 0; row < gh; ++row) {
                for (int col = 0; col < gw; ++col) {
                    const uint8_t byte = bits[bmap + (size_t)row * stride + (size_t)(col / 2)];
                    const unsigned nib = (col & 1) ? (byte & 0x0Fu) : (byte >> 4);
                    if (nib == 0) continue;
                    if (nib >= (unsigned)colours) {
                        free(atlas);
                        errno = EILSEQ; /* a nibble past the bank's palette is a malformed bitmap, never a guess */
                        return -1;
                    }
                    const unsigned word = (unsigned)be16s(palette + 2u * nib) & 0xffffu;
                    uint8_t *dst = atlas + ((cy + (size_t)row) * atlas_w + cx + (size_t)col) * 4u;
                    dst[0] = (uint8_t)((word >> 11 & 31) * 255 / 31);
                    dst[1] = (uint8_t)((word >> 6 & 31) * 255 / 31);
                    dst[2] = (uint8_t)((word >> 1 & 31) * 255 / 31);
                    dst[3] = word & 1 ? 255 : 0;
                }
            }
        }
        char pack_path[256];
        bad = inst_images_font_path(pack_path, sizeof pack_path, font, (unsigned)bank) ||
              snprintf(path, sizeof path, "%s/%s", stage, pack_path) >= (int)sizeof path ||
              write_rgba(path, (uint32_t)atlas_w, (uint32_t)atlas_h, atlas, write);
        free(atlas);
    }
    char metrics_path[64];
    if (!bad)
        bad = inst_images_font_metrics_path(metrics_path, sizeof metrics_path, font) ||
              snprintf(path, sizeof path, "%s/%s", stage, metrics_path) >= (int)sizeof path ||
              write(path, metrics, sizeof metrics);
    return bad ? -1 : 0;
}

int inst_images_export_archive_font(const char *stage, const uint8_t *rom, size_t size, unsigned font, InstWriteFile write)
{
    if (!stage || !rom || !write) {
        errno = EINVAL;
        return -1;
    }
    return export_archive_font(font, stage, rom, size, write);
}

int inst_images_export_boot(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write)
{
    char dir[4096], path[4096];
    if (!stage || !rom || !write) {
        errno = EINVAL;
        return -1;
    }
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    int w = 0, h = 0;
    uint8_t *splash = inst_title_decode(rom, size, &w, &h);
    if (!splash) {
        errno = EILSEQ;
        return -1;
    }
    uint32_t rw = 0, rh = 0, iw = 0, ih = 0;
    uint8_t *rock = inst_images_archive_texture(rom, size, ROCK_RECORD, &rw, &rh);
    uint8_t *inset = rock ? inst_images_archive_texture(rom, size, ROCK_INSET_RECORD, &iw, &ih) : nullptr;
    if (!rock || !inset) {
        free(splash);
        free(rock);
        free(inset);
        errno = EILSEQ;
        return -1;
    }
    uint32_t lw = (uint32_t)w, lh = (uint32_t)h;
    size_t fonts = 0;
    errno = EILSEQ; /* pictures too small for the logo's box hold no title */
    uint8_t *lifted = lift_title_logo(splash, w, h, rock, rw, rh, inset, iw, ih, &lw, &lh);
    int bad = !lifted || snprintf(path, sizeof path, "%s/logo.png", dir) >= (int)sizeof path ||
              write_rgba(path, lw, lh, lifted, write);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/rock.png", dir) >= (int)sizeof path ||
              write_rgba(path, rw, rh, rock, write);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/rock_inset.png", dir) >= (int)sizeof path ||
              write_rgba(path, iw, ih, inset, write);
    if (!bad) bad = inst_images_font_count(rom, size, &fonts);
    for (size_t font = 0; !bad && font < fonts; ++font)
        bad = inst_images_export_archive_font(stage, rom, size, (unsigned)font, write);
    free(lifted);
    free(splash);
    free(rock);
    free(inset);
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
 * Builds Sprite 2 of the world's sprite group in memory, as inst_images_export_font writes it, with no file made.
 *
 * @param world The world slice, big endian.
 * @param size Its length.
 * @param capture Receives the atlas and the widths. The caller frees capture->rgba.
 * @return 0 on success, -1 with errno set. A slice with no font sprite is EILSEQ.
 */
static int hud_font_build(const uint8_t *world, size_t size, InstFontCapture *capture)
{
    size_t count = 0;
    if (!world || !capture) {
        errno = EINVAL;
        return -1;
    }
    if (inst_world_group_count(world, size, INST_WORLD_GROUP_SPRITES, &count) || !count) {
        errno = EILSEQ;
        return -1;
    }
    uint8_t glyph_of[256];
    memset(glyph_of, 0xff, sizeof glyph_of);
    for (size_t i = 0; i < FONT_PAIRS; ++i) glyph_of[k_font_pairs[i][0]] = k_font_pairs[i][1];
    *capture = (InstFontCapture){0};
    for (size_t i = 0; i < count; ++i) {
        uint8_t *owned = nullptr;
        const uint8_t *block;
        size_t block_size = 0;
        if (inst_world_sprite_block(world, size, i, &owned, &block, &block_size)) {
            free(owned); /* an empty entry holds no sprite */
            continue;
        }
        if (block_size < 8 || ((unsigned)block[2] << 8 | block[3]) != FONT_SPRITE_ID) {
            free(owned);
            continue;
        }
        const size_t width = (size_t)FONT_COLUMNS * FONT_CELL, height = (size_t)FONT_ROWS * FONT_CELL;
        uint8_t *atlas = calloc(width * height, 4);
        if (!atlas) {
            free(owned);
            return -1;
        }
        int result = 0;
        uint8_t *widths = capture->widths;
        for (unsigned c = FONT_FIRST; !result && c < FONT_FIRST + FONT_COLUMNS * FONT_ROWS; ++c) {
            if (glyph_of[c] == 0xff) continue;
            int gw = 0, gh = 0;
            uint8_t *glyph = inst_sprite_decode_bundle(block, block_size, glyph_of[c], &gw, &gh);
            if (!glyph || gw > FONT_CELL || gh > FONT_CELL) {
                free(glyph);
                errno = EILSEQ;
                result = -1;
                break;
            }
            const size_t cell_x = (size_t)((c - FONT_FIRST) % FONT_COLUMNS) * FONT_CELL;
            const size_t cell_y = (size_t)((c - FONT_FIRST) / FONT_COLUMNS) * FONT_CELL;
            /* The glyph sits left aligned in its cell after its clear columns are trimmed, and the trimmed width is kept. */
            int first = 0;
            const int inked = inst_images_glyph_trim(glyph, gw, gh, &first);
            widths[c - FONT_FIRST] = (uint8_t)inked;
            for (int y = 0; inked && y < gh; ++y)
                memcpy(atlas + ((cell_y + (size_t)y) * width + cell_x) * 4,
                       glyph + ((size_t)y * (size_t)gw + (size_t)first) * 4, (size_t)inked * 4);
            free(glyph);
        }
        if (!result && glyph_of['%'] == 0xff) {
            uint8_t pct[FONT_CELL * FONT_CELL * 4];
            synthesize_percent_glyph(pct);
            int first = 0;
            const int inked = inst_images_glyph_trim(pct, FONT_CELL, FONT_CELL, &first);
            const size_t cell = (size_t)('%' - FONT_FIRST);
            const size_t cell_x = (cell % FONT_COLUMNS) * FONT_CELL;
            const size_t cell_y = (cell / FONT_COLUMNS) * FONT_CELL;
            widths[cell] = (uint8_t)inked;
            for (int y = 0; inked && y < FONT_CELL; ++y)
                memcpy(atlas + ((cell_y + (size_t)y) * width + cell_x) * 4,
                       pct + ((size_t)y * FONT_CELL + (size_t)first) * 4, (size_t)inked * 4);
        }
        free(owned);
        if (result) {
            free(atlas);
            return result;
        }
        capture->rgba = atlas;
        capture->width = (uint32_t)width;
        capture->height = (uint32_t)height;
        return 0;
    }
    errno = EILSEQ;
    return -1;
}

int inst_images_export_font(const char *stage, const uint8_t *world, size_t size, InstWriteFile write)
{
    if (!stage || !world || !write) {
        errno = EINVAL;
        return -1;
    }
    char dir[4096], data_dir[4096], hud_path[4096], hud_widths_path[4096];
    if (snprintf(dir, sizeof dir, "%s/" INST_IMAGES_FONTS_DIR, stage) >= (int)sizeof dir ||
        snprintf(data_dir, sizeof data_dir, "%s/data", stage) >= (int)sizeof data_dir ||
        snprintf(hud_path, sizeof hud_path, "%s/hud_font.png", dir) >= (int)sizeof hud_path ||
        snprintf(hud_widths_path, sizeof hud_widths_path, "%s/" INST_IMAGES_HUD_FONT_WIDTHS, stage) >=
            (int)sizeof hud_widths_path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    InstFontCapture font;
    if (hud_font_build(world, size, &font)) return -1;
    int result = make_dir(dir) || make_dir(data_dir) ||
                         write_rgba(hud_path, font.width, font.height, font.rgba, write) ||
                         write(hud_widths_path, font.widths, sizeof font.widths)
                     ? -1
                     : 0;
    free(font.rgba);
    return result;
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
    if (!spec || spec->width != width || spec->height != height || !spec->pack_path) {
        errno = EILSEQ;
        return -1;
    }
    if (snprintf(path, sizeof path, "%s/%s", stage, spec->pack_path) >= (int)sizeof path) {
        errno = ENAMETOOLONG;
        return -1;
    }
    const size_t bytes = (size_t)width * (size_t)height * 4u;
    uint8_t *rgba = malloc(bytes);
    if (!rgba) return -1;
    int result = -1;
    if (skin_pixels(theme, skin, rgba, bytes) != bytes) errno = EILSEQ;
    else result = write_rgba(path, (uint32_t)width, (uint32_t)height, rgba, write);
    free(rgba);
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
