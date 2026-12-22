/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world texture export of inst_images.h. */
#include "packaging/native/inst_images.h"

#include <errno.h>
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
 * at 24. Record 0 is the title picture (inst_title.h) and record 1 the notice backdrop. */
enum { ARCHIVE = 0x200000, TABLE_WORD = 0, TABLE_END_WORD = 1, IMAGES_WORD = 16, RECORD_BYTES = 28, LEGAL_RECORD = 1 };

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
    if (snprintf(top, sizeof top, "%s/images", stage) >= (int)sizeof top ||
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
static uint8_t *archive_texture(const uint8_t *rom, size_t size, size_t index, uint32_t *width, uint32_t *height)
{
    if (size < (size_t)ARCHIVE + 4u * (IMAGES_WORD + 1u)) return nullptr;
    const uint8_t *header = rom + ARCHIVE;
    const size_t table = be32(header + 4 * TABLE_WORD), end = be32(header + 4 * TABLE_END_WORD),
                 images = be32(header + 4 * IMAGES_WORD), room_total = size - ARCHIVE;
    if (end < table || end > room_total || index >= (end - table) / RECORD_BYTES || images >= room_total) return nullptr;
    const uint8_t *record = header + table + index * RECORD_BYTES;
    const int bits = be16s(record + 8), w = be16s(record + 10), h = be16s(record + 12), colours = be16s(record + 14);
    const size_t image = be32(record + 20), palette = be32(record + 24), room = room_total - images;
    if (bits != 8 || w < 16 || h < 16 || w > INST_TITLE_MAX || h > INST_TITLE_MAX || colours < 1 || colours > 256 ||
        image > room || (size_t)w * (size_t)h > room - image || palette > room || 2u * (size_t)colours > room - palette)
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
    for (size_t i = 0; i < (size_t)w * (size_t)h; ++i) {
        const uint8_t pixel = header[images + image + i];
        if (pixel >= colours) {
            free(out);
            return nullptr;
        }
        memcpy(out + 4 * i, colour[pixel], 4);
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
 * Exports the boot pictures from the menu resource archive: images/ui/logo.png is the title picture of inst_title.h
 * and images/ui/legal.png is the notice backdrop, record 1 of the archive's texture table.
 * @param stage The staging folder, which already exists.
 * @param rom The normalised big endian ROM.
 * @param size Its length.
 * @param write Writes one new file.
 * @return 0 on success, -1 with errno set. A ROM whose archive lacks either picture is EILSEQ.
 */
int inst_images_export_boot(const char *stage, const uint8_t *rom, size_t size, InstWriteFile write)
{
    char dir[4096], path[4096];
    uint32_t width = 0, height = 0;
    if (!stage || !rom || !write) {
        errno = EINVAL;
        return -1;
    }
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    int w = 0, h = 0;
    uint8_t *logo = inst_title_decode(rom, size, &w, &h);
    if (!logo) {
        errno = EILSEQ;
        return -1;
    }
    int bad = snprintf(path, sizeof path, "%s/logo.png", dir) >= (int)sizeof path ||
              write_rgba(path, (uint32_t)w, (uint32_t)h, logo, write);
    free(logo);
    if (bad) return -1;
    uint8_t *legal = archive_texture(rom, size, LEGAL_RECORD, &width, &height);
    if (!legal) {
        errno = EILSEQ;
        return -1;
    }
    bad = snprintf(path, sizeof path, "%s/legal.png", dir) >= (int)sizeof path || write_rgba(path, width, height, legal, write);
    free(legal);
    return bad ? -1 : 0;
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

int inst_images_export_font(const char *stage, const uint8_t *world, size_t size, InstWriteFile write)
{
    char dir[4096], path[4096];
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
    if (ui_dir(stage, dir, sizeof dir)) return -1;
    if (snprintf(path, sizeof path, "%s/font.png", dir) >= (int)sizeof path) {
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
            for (int y = 0; y < gh; ++y)
                memcpy(atlas + ((cell_y + (size_t)y) * width + cell_x) * 4, glyph + (size_t)y * (size_t)gw * 4,
                       (size_t)gw * 4);
            free(glyph);
        }
        free(owned);
        if (!result) result = write_rgba(path, (uint32_t)width, (uint32_t)height, atlas, write);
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
