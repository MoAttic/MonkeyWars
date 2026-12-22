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
        if (inst_world_sprite_block(world, size, i, &owned, &block, &block_size)) {
            free(owned); /* an empty entry holds no sprite */
            continue;
        }
        const int unreadable = inst_world_sprite_export(block, block_size, &files);
        free(owned);
        if (unreadable) continue;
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
            if (snprintf(path, sizeof path, "%s/whoosh_%02zu.png", dir, k) >= (int)sizeof path) {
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

/**
 * Exports the boot pictures from the menu resource archive: images/ui/logo.png is the title picture of inst_title.h,
 * images/ui/rock.png the cartridge rock, record 1 of the archive's texture table, and images/ui/rock_inset.png the
 * rock's inset, record 7.
 * @param stage The staging folder, which already exists.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks any of the three pictures is EILSEQ.
 */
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
 * @return Malloc'd RGBA buffer, or nullptr when the inputs are synthetic sizes smaller than the cartridge art.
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

/** One font of the menu resource archive and the files it exports. */
typedef struct {
    unsigned index;        /**< the record of the archive's font table */
    int cell;              /**< the square cell of the 16 by 6 atlas */
    int baseline;          /**< the cell row a glyph's offset is measured from */
    const char *png;       /**< the atlas file below the staging folder */
    const char *widths;    /**< the 96 byte width table below the staging folder */
    bool tight;            /**< crop every glyph to its inked columns and the atlas cell to the inked rows of the font */
} ArchiveFont;

/* Font 0 is the menu font: sharp anti-aliased proportional glyphs whose stored cell is far larger than their ink, so its
 * atlas is cropped to the ink. Font 1 is the thin 6 pixel title prompt font and keeps its stored cell. */
static const ArchiveFont k_menu_font = {0, 16, 12, "fonts/font.png", INST_IMAGES_FONT_WIDTHS, true};
static const ArchiveFont k_prompt_font = {1, 12, 8, "fonts/prompt_font.png", "data/ui_prompt_font_widths.bin", false};

/**
 * Crops a 16 by 6 grid of square cells to the ink: each glyph keeps its inked columns left aligned, and the cell shrinks
 * to the widest glyph and to the rows between the highest and lowest inked row of any glyph.
 * @param src The grid, RGBA.
 * @param cell The side of a source cell.
 * @param cols The columns of the grid.
 * @param rows The rows of the grid.
 * @param widths In the source's inked columns per glyph, out the cropped widths.
 * @param out_w Receives the cropped cell width.
 * @param out_h Receives the cropped cell height.
 * @return The cropped grid, to free, or nullptr with errno set when the grid has no ink.
 */
static uint8_t *crop_font_grid(const uint8_t *src, int cell, int cols, int rows, uint8_t *widths, int *out_w, int *out_h)
{
    const int stride = cols * cell;
    int top = cell, bottom = -1, wide = 0;
    int first[96] = {0};
    for (int idx = 0; idx < cols * rows; ++idx) {
        const int cx = (idx % cols) * cell, cy = (idx / cols) * cell;
        int low = cell, high = -1;
        for (int y = 0; y < cell; ++y)
            for (int x = 0; x < cell; ++x)
                if (src[((size_t)(cy + y) * (size_t)stride + (size_t)(cx + x)) * 4u + 3u]) {
                    if (y < top) top = y;
                    if (y > bottom) bottom = y;
                    if (x < low) low = x;
                    if (x > high) high = x;
                }
        first[idx] = high < 0 ? 0 : low;
        widths[idx] = (uint8_t)(high < 0 ? 0 : high - low + 1);
        if (widths[idx] > wide) wide = widths[idx];
    }
    if (bottom < 0) {
        errno = EILSEQ;
        return nullptr;
    }
    const int ch = bottom - top + 1;
    uint8_t *out = calloc((size_t)cols * (size_t)wide * (size_t)rows * (size_t)ch * 4u, 1u);
    if (!out) {
        errno = ENOMEM;
        return nullptr;
    }
    for (int idx = 0; idx < cols * rows; ++idx) {
        const int cx = (idx % cols) * cell + first[idx], cy = (idx / cols) * cell + top;
        const int ox = (idx % cols) * wide, oy = (idx / cols) * ch;
        for (int y = 0; y < ch; ++y)
            memcpy(out + ((size_t)(oy + y) * (size_t)(cols * wide) + (size_t)ox) * 4u,
                   src + ((size_t)(cy + y) * (size_t)stride + (size_t)cx) * 4u, (size_t)widths[idx] * 4u);
    }
    *out_w = wide;
    *out_h = ch;
    return out;
}

/* Exports one 4bpp anti-aliased font of the menu resource archive as a 16x6 grid of square cells and its 96 glyph widths.
 * A malformed archive is EILSEQ: the game's menu text has no other source. */
static int export_archive_font(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write,
                               const ArchiveFont *font)
{
    enum {
        FONT_TABLE_WORD = 2,
        FONT_TABLE_LEN_WORD = 3,
        FONT_DATA_WORD = 6,
        FONT_DATA_LEN_WORD = 7,
        CHAR_DATA_WORD = 18,
        CHAR_DATA_LEN_WORD = 19,
        FONT_RECORD_BYTES = 32,
        COLS = 16,
        ROWS = 6,
    };
    const int CELL = font->cell;
    const int ATLAS_W = COLS * CELL;
    const int ATLAS_H = ROWS * CELL;
    if (size < (size_t)ARCHIVE + 84u) {
        errno = EILSEQ;
        return -1;
    }
    const uint8_t *hdr = rom + ARCHIVE;
    const size_t room = size - ARCHIVE;
    const size_t ftable = be32(hdr + 4u * FONT_TABLE_WORD);
    const size_t ftable_len = be32(hdr + 4u * FONT_TABLE_LEN_WORD);
    const size_t fdata = be32(hdr + 4u * FONT_DATA_WORD);
    const size_t fdata_len = be32(hdr + 4u * FONT_DATA_LEN_WORD);
    const size_t cdata = be32(hdr + 4u * CHAR_DATA_WORD);
    const size_t cdata_len = be32(hdr + 4u * CHAR_DATA_LEN_WORD);
    if (ftable_len < (font->index + 1u) * FONT_RECORD_BYTES || ftable > room || ftable_len > room - ftable ||
        fdata > room || fdata_len > room - fdata || cdata > room || cdata_len > room - cdata) {
        errno = EILSEQ;
        return -1;
    }
    const uint8_t *frec = hdr + ftable + font->index * FONT_RECORD_BYTES;
    const unsigned shades = ((unsigned)frec[8] << 8) | (unsigned)frec[9];
    const size_t gtable = be32(frec + 20);
    if (gtable > fdata_len || 96u * 8u > fdata_len - gtable) {
        errno = EILSEQ;
        return -1;
    }

    uint8_t *atlas = calloc((size_t)ATLAS_W * (size_t)ATLAS_H * 4u, 1u);
    if (!atlas) {
        errno = ENOMEM;
        return -1;
    }
    uint8_t widths[96];
    memset(widths, 0, sizeof widths);

    const uint8_t *glyphs = hdr + fdata + gtable;
    const uint8_t *bits = hdr + cdata;
    for (int idx = 0; idx < 96; ++idx) {
        const int ch = 32 + idx;
        int src = idx;
        const uint8_t *g = glyphs + src * 8;
        int gw = (int)(int8_t)g[4], gh = (int)(int8_t)g[5], pw = (int)(int8_t)g[6], oy = (int)(int8_t)g[7];
        if ((gw <= 0 || gh <= 0) && ch >= 'a' && ch <= 'z') {
            src = (ch - 32) - 32;
            g = glyphs + src * 8;
            gw = (int)(int8_t)g[4];
            gh = (int)(int8_t)g[5];
            pw = (int)(int8_t)g[6];
            oy = (int)(int8_t)g[7];
        }
        if (gw <= 0 || gh <= 0 || pw <= 0) continue;
        const size_t bmap = be32(g);
        const size_t stride = (size_t)pw / 2u;
        if (stride == 0 || bmap > cdata_len || (size_t)gh * stride > cdata_len - bmap) continue;

        const int cx = (idx % COLS) * CELL;
        const int cy = (idx / COLS) * CELL;
        const int y_base = font->baseline + oy;
        const int draw_w = gw > CELL ? CELL : gw;
        for (int row = 0; row < gh; ++row) {
            const int dy = y_base + row;
            if (dy < 0 || dy >= CELL) continue;
            for (int col = 0; col < draw_w; ++col) {
                const uint8_t byte = bits[bmap + (size_t)row * stride + (size_t)(col / 2)];
                const unsigned nib = (col & 1) ? (byte & 0x0Fu) : (byte >> 4);
                if (nib == 0) continue;
                uint8_t alpha;
                if (shades == 8u) {
                    /* Menu Archive Font 0 uses an 8-entry palette where 0 is transparent, 1 is solid foreground,
                     * and 2..7 step linearly down to the faintest anti-aliased edge. */
                    if (nib >= 8u) continue;
                    alpha = (uint8_t)(((8u - nib) * 255u + 3u) / 7u);
                } else {
                    alpha = (uint8_t)((nib * 255u + 7u) / 15u);
                }
                uint8_t *dst = atlas + ((size_t)(cy + dy) * ATLAS_W + (size_t)(cx + col)) * 4u;
                dst[0] = 255;
                dst[1] = 255;
                dst[2] = 255;
                dst[3] = alpha;
            }
        }
        widths[idx] = (uint8_t)draw_w;
    }

    uint8_t *cropped = nullptr;
    int out_w = ATLAS_W, out_h = ATLAS_H;
    if (font->tight) {
        int cell_w = 0, cell_h = 0;
        cropped = crop_font_grid(atlas, CELL, COLS, ROWS, widths, &cell_w, &cell_h);
        if (!cropped) {
            free(atlas);
            return -1;
        }
        out_w = COLS * cell_w;
        out_h = ROWS * cell_h;
    }

    char fonts_dir[4096], data_dir[4096], path[4096];
    int bad = snprintf(fonts_dir, sizeof fonts_dir, "%s/fonts", stage) >= (int)sizeof fonts_dir ||
              snprintf(data_dir, sizeof data_dir, "%s/data", stage) >= (int)sizeof data_dir ||
              make_dir(fonts_dir) || make_dir(data_dir);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/%s", stage, font->png) >= (int)sizeof path ||
              write_rgba(path, (uint32_t)out_w, (uint32_t)out_h, cropped ? cropped : atlas, write);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/%s", stage, font->widths) >= (int)sizeof path ||
              write(path, widths, sizeof widths);
    free(cropped);
    free(atlas);
    return bad ? -1 : 0;
}

int inst_images_export_archive_fonts(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write)
{
    if (!stage || !rom || !write) {
        errno = EINVAL;
        return -1;
    }
    if (export_archive_font(stage, rom, size, write, &k_menu_font)) return -1;
    return export_archive_font(stage, rom, size, write, &k_prompt_font);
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
    uint8_t *lifted = lift_title_logo(splash, w, h, rock, rw, rh, inset, iw, ih, &lw, &lh);
    uint8_t *logo_pixels = lifted ? lifted : splash;
    int bad = snprintf(path, sizeof path, "%s/logo.png", dir) >= (int)sizeof path ||
              write_rgba(path, lw, lh, logo_pixels, write);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/rock.png", dir) >= (int)sizeof path ||
              write_rgba(path, rw, rh, rock, write);
    if (!bad)
        bad = snprintf(path, sizeof path, "%s/rock_inset.png", dir) >= (int)sizeof path ||
              write_rgba(path, iw, ih, inset, write);
    if (!bad)
        bad = inst_images_export_archive_fonts(stage, rom, size, write);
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

/* The font sprite of the world's sprite group and the atlas the UI reads: 16 by 6 cells of 24 pixels, characters 32 to 127. */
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

int inst_images_export_font(const char *stage, const uint8_t *world, size_t size, InstWriteFile write)
{
    char dir[4096], path[4096], widths_path[4096];
    size_t count = 0;
    if (!stage || !world || !write) {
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
    if (snprintf(dir, sizeof dir, "%s/" INST_IMAGES_FONTS_DIR, stage) >= (int)sizeof dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(dir)) return -1;
    char data_dir[4096];
    if (snprintf(data_dir, sizeof data_dir, "%s/data", stage) >= (int)sizeof data_dir) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (make_dir(data_dir)) return -1;
    if (snprintf(path, sizeof path, "%s/hud_font.png", dir) >= (int)sizeof path ||
        snprintf(widths_path, sizeof widths_path, "%s/" INST_IMAGES_HUD_FONT_WIDTHS, stage) >= (int)sizeof widths_path) {
        errno = ENAMETOOLONG;
        return -1;
    }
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
        uint8_t widths[FONT_COLUMNS * FONT_ROWS] = {0};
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
        if (!result) result = write_rgba(path, (uint32_t)width, (uint32_t)height, atlas, write);
        if (!result && write(widths_path, widths, sizeof widths)) result = -1;
        free(atlas);
        return result;
    }
    errno = EILSEQ;
    return -1;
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
 * Renders every skin of the shared theme, from MWUI_SKIN_PANEL through MWUI_SKIN_COUNT minus one, at its pack path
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
    for (int skin = MWUI_SKIN_PANEL; skin < MWUI_SKIN_COUNT; skin++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        if (!spec) {
            errno = EILSEQ;
            return -1;
        }
        if (export_skin(stage, theme, (MwuiSkin)skin, spec->width, spec->height, write)) return -1;
    }
    return 0;
}
