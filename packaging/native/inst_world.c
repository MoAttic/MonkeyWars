/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24U | (uint32_t)p[1] << 16U | (uint32_t)p[2] << 8U | (uint32_t)p[3];
}

static void put32(uint8_t *p, uint32_t v);
static void sampled_size(const uint8_t *info, unsigned *log2_w, unsigned *log2_h);

/* One section of a pack {count, count + 1 offsets, sections}. False for an index or bounds the pack cannot hold. */
static bool section(const uint8_t *pack, size_t size, size_t index, const uint8_t **out, size_t *length) {
    if (size < 8)
        return false;
    size_t count = word(pack);
    if (!count || count > (size - 4) / 4 - 1 || index >= count)
        return false;
    size_t start = word(pack + 4 + 4 * index), end = word(pack + 8 + 4 * index);
    if (start < 4 * (count + 2) || start > end || end > size)
        return false;
    *out = pack + start;
    *length = end - start;
    return true;
}

static size_t section_count(const uint8_t *pack, size_t size) {
    if (size < 8)
        return 0;
    size_t count = word(pack);
    return count && count <= (size - 4) / 4 - 1 ? count : 0;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)(v >> 16U);
    p[2] = (uint8_t)(v >> 8U);
    p[3] = (uint8_t)v;
}

/* True when the first frame holds every pixel of its format. */
static bool frame_holds(const InstWorldTexture *texture, size_t first_size) {
    size_t pixels = (size_t)texture->width * texture->height;
    switch (texture->format) {
    case 0: return first_size >= pixels;
    case 1:
    case 3:
    case 5: return first_size >= (size_t)((texture->width + 1) / 2) * texture->height;
    case 2: return first_size >= pixels * 4;
    case 4: return first_size >= pixels * 2;
    default: return false;
    }
}

/* The info section and the frame pack of a texture block. */
static bool info_and_frames(const uint8_t *block, size_t size, const uint8_t **info, const uint8_t **frames,
                            size_t *frames_size) {
    size_t info_size;
    if (section_count(block, size) < 2 || !section(block, size, 0, info, &info_size) || info_size < 4)
        return false;
    return section(block, size, 1, frames, frames_size);
}

int inst_world_texture_shape(const uint8_t *block, size_t size, InstWorldTexture *texture) {
    const uint8_t *info, *frames, *palettes;
    size_t frames_size, palettes_size;
    *texture = (InstWorldTexture){0};
    if (!info_and_frames(block, size, &info, &frames, &frames_size))
        return -1;
    size_t frame_count = section_count(frames, frames_size);
    const uint8_t *first;
    size_t first_size;
    if (!frame_count || !section(frames, frames_size, 0, &first, &first_size))
        return -1;
    unsigned log2_w, log2_h;
    sampled_size(info, &log2_w, &log2_h);
    texture->format = info[0];
    texture->width = 1u << log2_w;
    texture->height = 1u << log2_h;
    texture->shift_s = info[2];
    texture->shift_t = info[3];
    texture->frame_ticks = info[1];
    texture->frames = frame_count;
    texture->frame_bytes = first_size;
    if (section_count(block, size) >= 3 && section(block, size, 2, &palettes, &palettes_size) && palettes_size >= 8)
        texture->palettes = section_count(palettes, palettes_size);
    return frame_holds(texture, first_size) ? 0 : -1;
}

/* Unpacks one entry of a root group, in a world with more groups than `needed`. */
static int unpack_entry(const uint8_t *world, size_t size, unsigned needed, unsigned group, size_t index,
                        uint8_t **owned, const uint8_t **bytes, size_t *length) {
    const uint8_t *directory, *entry;
    size_t directory_size, entry_size;
    *owned = NULL;
    if (section_count(world, size) <= needed || !section(world, size, group, &directory, &directory_size))
        return -1;
    if (!section(directory, directory_size, index, &entry, &entry_size) || !entry_size)
        return -1;
    *bytes = inst_rnc_unpack_block(entry, entry_size, owned, length);
    return *bytes ? 0 : -1;
}

int inst_world_texture_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **block,
                             size_t *block_size) {
    return unpack_entry(world, size, INST_WORLD_GROUP_SPRITES, INST_WORLD_GROUP_TEXTURES, index, owned, block,
                        block_size);
}

/**
 * Unpacks one root group of the world slice, whole. A group that is no RNC stream comes back as it is.
 * @param world The slice's bytes, big endian.
 * @param size The slice's length.
 * @param group The root group.
 * @param owned Receives a malloc'd buffer the caller frees, or NULL when the group was plain bytes.
 * @param bytes Receives the group's bytes.
 * @param length Receives their length.
 * @return 0 on success, -1 for a group that is missing, empty or does not unpack.
 */
static int inst_world_group_bytes(const uint8_t *world, size_t size, unsigned group, uint8_t **owned,
                                  const uint8_t **bytes, size_t *length) {
    const uint8_t *raw;
    size_t raw_size;
    *owned = NULL;
    if (section_count(world, size) <= group || !section(world, size, group, &raw, &raw_size) || !raw_size)
        return -1;
    *bytes = inst_rnc_unpack_block(raw, raw_size, owned, length);
    return *bytes ? 0 : -1;
}

int inst_world_group_count(const uint8_t *world, size_t size, unsigned group, size_t *count) {
    uint8_t *owned;
    const uint8_t *bytes;
    size_t length;
    if (inst_world_group_bytes(world, size, group, &owned, &bytes, &length))
        return -1;
    *count = length >= 8 && word(bytes) <= (length - 4) / 4 - 1 ? word(bytes) : 0;
    free(owned);
    return 0;
}

int inst_world_group_entry(const uint8_t *world, size_t size, unsigned group, size_t index, uint8_t **owned,
                           const uint8_t **bytes, size_t *length) {
    return unpack_entry(world, size, group, group, index, owned, bytes, length);
}

int inst_world_pack_section(const uint8_t *pack, size_t size, size_t index, const uint8_t **out, size_t *length) {
    return section(pack, size, index, out, length) ? 0 : -1;
}

size_t inst_world_pack_count(const uint8_t *pack, size_t size) {
    return section_count(pack, size);
}

static uint8_t widen(unsigned five) {
    return (uint8_t)(five << 3U | five >> 2U);
}

static void rgba16(unsigned v, uint8_t *o) {
    o[0] = widen(v >> 11U & 31U);
    o[1] = widen(v >> 6U & 31U);
    o[2] = widen(v >> 1U & 31U);
    o[3] = v & 1U ? 255 : 0;
}

/* The log2 sizes a texture is sampled at: the info's, or level 0 of the tile lists for formats 4 and 5. */
static void sampled_size(const uint8_t *info, unsigned *log2_w, unsigned *log2_h) {
    if (info[0] == 4 || info[0] == 5) {
        *log2_w = *log2_h = info[0] == 4 ? 5u : 6u;
        return;
    }
    *log2_w = info[2] < 9 ? info[2] : 9;
    *log2_h = info[3] < 9 ? info[3] : 9;
}

int inst_world_texture_frame(const uint8_t *block, size_t size, size_t frame, const uint8_t **bytes, size_t *length) {
    const uint8_t *frames;
    size_t frames_size;
    return section(block, size, 1, &frames, &frames_size) && section(frames, frames_size, frame, bytes, length) ? 0 : -1;
}

int inst_world_texture_frame_key(const uint8_t *block, size_t size, size_t frame, uint64_t *key) {
    const uint8_t *info, *bytes;
    size_t info_size, length;
    if (!section(block, size, 0, &info, &info_size) || info_size < 4 ||
        inst_world_texture_frame(block, size, frame, &bytes, &length))
        return -1;
    *key = inst_world_frame_key(info, bytes, length);
    return 0;
}

int inst_world_texture_palette(const uint8_t *block, size_t size, size_t palette, const uint8_t **bytes, size_t *length) {
    const uint8_t *palettes;
    size_t palettes_size;
    return section_count(block, size) >= 3 && section(block, size, 2, &palettes, &palettes_size) &&
                   section(palettes, palettes_size, palette, bytes, length)
               ? 0
               : -1;
}

/* The texels of one frame and, for a paletted format, its colours. */
typedef struct {
    unsigned format;
    const uint8_t *texels, *colours;
    size_t row, colour_size;
} Texels;

/* The colour of a palette index of a CI or IA16 texture. */
static void paint_index(const Texels *t, unsigned index, uint8_t *o) {
    if (2u * index + 1u >= t->colour_size) { /* past a short palette: transparent black */
        memset(o, 0, 4);
        return;
    }
    const uint8_t *c = t->colours + (size_t)2 * index;
    if (t->format == 3) { /* IA16 colours: intensity then alpha */
        o[0] = o[1] = o[2] = c[0];
        o[3] = c[1];
    } else {
        rgba16((unsigned)c[0] << 8U | (unsigned)c[1], o);
    }
}

static void paint_texel(const Texels *t, size_t x, size_t y, uint8_t *o) {
    const bool tmem = t->format == 4 || t->format == 5;
    const size_t swap = tmem && (y & 1U) ? 4 : 0;
    const uint8_t *texels = t->texels;
    const size_t row = t->row;
    unsigned index;
    switch (t->format) {
    case 2:
        memcpy(o, texels + y * row + 4 * x, 4);
        return;
    case 4: {
        const size_t at = (y * row + 2 * x) ^ swap;
        rgba16((unsigned)texels[at] << 8U | (unsigned)texels[at + 1], o);
        return;
    }
    case 5: {
        const uint8_t b = texels[(y * row + x / 2) ^ swap];
        const unsigned n = x & 1U ? (unsigned)b & 15U : (unsigned)b >> 4U;
        memset(o, (int)(n << 4U | n), 4);
        return;
    }
    case 0:
        index = texels[y * row + x];
        break;
    default: /* CI4, the high nibble first */
        index = x & 1U ? (unsigned)texels[y * row + x / 2] & 15U : (unsigned)texels[y * row + x / 2] >> 4U;
        break;
    }
    paint_index(t, index, o);
}

/* The info section and the texels of one frame, of a format that is known. */
static bool frame_texels(const uint8_t *block, size_t size, size_t frame, const uint8_t **info, const uint8_t **texels,
                         size_t *texel_size) {
    const uint8_t *frames;
    size_t frames_size;
    if (!info_and_frames(block, size, info, &frames, &frames_size))
        return false;
    return (*info)[0] <= 5 && section(frames, frames_size, frame, texels, texel_size);
}

/* The colours of one palette, which holds at least one. */
static bool palette_colours(const uint8_t *block, size_t size, size_t palette, Texels *t) {
    const uint8_t *palettes;
    size_t palettes_size;
    if (section_count(block, size) < 3 || !section(block, size, 2, &palettes, &palettes_size) ||
        !section(palettes, palettes_size, palette, &t->colours, &t->colour_size))
        return false;
    return t->colour_size >= 2;
}

int inst_world_texture_rgba(const uint8_t *block, size_t size, size_t frame, size_t palette, InstWorldImage *out) {
    static const uint8_t bits[6] = {8, 4, 32, 4, 16, 4};
    static const bool paletted[6] = {true, true, false, true, false, false};
    const uint8_t *info;
    Texels t = {0};
    size_t texel_size;
    *out = (InstWorldImage){0};
    if (!frame_texels(block, size, frame, &info, &t.texels, &texel_size))
        return -1;
    t.format = info[0];
    unsigned log2_w, log2_h;
    sampled_size(info, &log2_w, &log2_h);
    const size_t w = (size_t)1 << log2_w, h = (size_t)1 << log2_h;
    t.row = (bits[t.format] * w + 7) / 8;
    if (texel_size < t.row * h)
        return -1;
    if (paletted[t.format] && !palette_colours(block, size, palette, &t))
        return -1;
    uint8_t *rgba = malloc(w * h * 4);
    if (!rgba)
        return -1;
    for (size_t y = 0; y < h; ++y)
        for (size_t x = 0; x < w; ++x)
            paint_texel(&t, x, y, rgba + 4 * (y * w + x));
    *out = (InstWorldImage){(uint32_t)w, (uint32_t)h, rgba};
    return 0;
}

int inst_world_sprite_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **bundle,
                            size_t *bundle_size) {
    return unpack_entry(world, size, INST_WORLD_GROUP_SPRITES, INST_WORLD_GROUP_SPRITES, index, owned, bundle,
                        bundle_size);
}

/* A sprite's tiles: columns of 32 pixels whose last is the rest of the width rounded up to 16, rows of 32 pixels whose
 * last is the rest of the height. Every one of the 69 sprites of the cartridge is tiled so. */
enum { SPRITE_TILE = 32, SPRITE_TILES = 64, SPRITE_FRAMES = 4096 };

static size_t tile_widths(unsigned width, unsigned *out) {
    size_t n = 0;
    for (unsigned left = width; left;) {
        unsigned take = left < SPRITE_TILE ? left : SPRITE_TILE;
        if (n == SPRITE_TILES)
            return 0;
        out[n++] = (take + 15) / 16 * 16;
        left -= take;
    }
    return n;
}

static size_t tile_heights(unsigned height, unsigned *out) {
    size_t n = 0;
    for (unsigned left = height; left;) {
        unsigned take = left < SPRITE_TILE ? left : SPRITE_TILE;
        if (n == SPRITE_TILES)
            return 0;
        out[n++] = take;
        left -= take;
    }
    return n;
}

static unsigned half_word(const uint8_t *p) {
    return (unsigned)p[0] << 8U | (unsigned)p[1];
}

/* The tile columns and rows of a frame. */
typedef struct {
    size_t nc, nr;
    unsigned wd[SPRITE_TILES], ht[SPRITE_TILES];
} Layout;

/* False for a picture with no tiles or too many. */
static bool lay_tiles(unsigned width, unsigned height, Layout *layout) {
    layout->nc = tile_widths(width, layout->wd);
    layout->nr = tile_heights(height, layout->ht);
    return layout->nc && layout->nr;
}

/* The columns that the tiles hold past the width. */
static size_t pad_columns(const Layout *layout, unsigned width) {
    size_t tiled = 0;
    for (size_t c = 0; c < layout->nc; ++c)
        tiled += layout->wd[c];
    return tiled - width;
}

/* The bytes of one tile after its size words: opacity nibbles, and colour words before them for kind 0. */
static size_t tile_size(unsigned tag, size_t area) {
    return tag ? area / 2 : area * 2 + area / 2;
}

/* A frame being exported. */
typedef struct {
    unsigned tag, width, height;
    size_t pad_width, pad_unit;
    uint8_t *canvas, *pad;
    uint32_t *zeros; /* the pixels whose low colour bit is clear */
    size_t zero_count, zero_cap;
    bool padded;
} Exported;

static bool add_zero(Exported *e, uint32_t at) {
    if (e->zero_count == e->zero_cap) {
        e->zero_cap = e->zero_cap ? 2 * e->zero_cap : 64;
        uint32_t *more = realloc(e->zeros, e->zero_cap * sizeof *e->zeros);
        if (!more)
            return false;
        e->zeros = more;
    }
    e->zeros[e->zero_count++] = at;
    return true;
}

/* A pixel inside the picture goes to the canvas, one past its width to the padding. */
static bool export_pixel(Exported *e, size_t x, size_t y, unsigned alpha, unsigned colour) {
    const unsigned tag = e->tag;
    if (x < e->width) {
        uint8_t *px = e->canvas + (y * e->width + x) * 4;
        px[0] = tag ? 255 : widen(colour >> 11U & 31U);
        px[1] = tag ? 255 : widen(colour >> 6U & 31U);
        px[2] = tag ? 255 : widen(colour >> 1U & 31U);
        px[3] = (uint8_t)(alpha * 17);
        if (!tag && !(colour & 1U))
            return add_zero(e, (uint32_t)(y * e->width + x));
    } else {
        uint8_t *px = e->pad + (y * e->pad_width + (x - e->width)) * e->pad_unit;
        if (!tag) {
            px[0] = (uint8_t)(colour >> 8U);
            px[1] = (uint8_t)colour;
        }
        px[e->pad_unit - 1] = (uint8_t)alpha;
        e->padded = e->padded || colour || alpha;
    }
    return true;
}

/* The tile of column c and row r at *pos, which moves past it. */
static bool export_tile(Exported *e, const uint8_t *b, size_t n, size_t *pos, const Layout *layout, size_t c,
                        size_t r) {
    const unsigned *wd = layout->wd, *ht = layout->ht;
    if (n - *pos < 8 || word(b + *pos) != wd[c] || word(b + *pos + 4) != ht[r])
        return false;
    size_t area = (size_t)wd[c] * ht[r], bytes = tile_size(e->tag, area);
    if (bytes > n - *pos - 8)
        return false;
    const uint8_t *pixels = b + *pos + 8, *opacity = pixels + (e->tag ? 0 : area * 2);
    for (size_t k = 0; k < area; ++k) {
        size_t x = c * SPRITE_TILE + k % wd[c], y = r * SPRITE_TILE + k / wd[c];
        unsigned alpha = k & 1U ? (unsigned)opacity[k >> 1U] & 15U : (unsigned)opacity[k >> 1U] >> 4U;
        unsigned colour = e->tag ? 0 : half_word(pixels + 2 * k);
        if (!export_pixel(e, x, y, alpha, colour))
            return false;
    }
    *pos += 8 + bytes;
    return true;
}

/* The PNG of an exported frame, with what it cannot hold in its private chunk. */
static int write_frame(const Exported *e, InstWorldFile *file) {
    InstPng image = {.width = e->width, .height = e->height, .depth = 8, .type = INST_PNG_RGBA,
                     .stride = 4 * (size_t)e->width, .rows = e->canvas};
    uint8_t *extra = NULL;
    const size_t zero_count = e->zero_count, pad_bytes = e->pad_width * e->height * e->pad_unit;
    if (zero_count || e->padded) {
        image.extra_size = 4 + 4 * zero_count + (e->padded ? pad_bytes : 0);
        extra = malloc(image.extra_size);
        if (!extra)
            return -1;
        put32(extra, (uint32_t)zero_count);
        for (size_t i = 0; i < zero_count; ++i)
            put32(extra + 4 + 4 * i, e->zeros[i]);
        if (e->padded)
            memcpy(extra + 4 + 4 * zero_count, e->pad, pad_bytes);
        image.extra = extra;
    }
    const int result = inst_png_write(&image, &file->data, &file->size);
    free(extra);
    return result;
}

/* One frame's grid: header, then each tile as its width, height, colour words (kind 0) and opacity nibbles. Returns the
 * file of the frame and the position after the grid. */
static int sprite_frame_export(const uint8_t *b, size_t n, size_t grid, unsigned tag, InstWorldFile *file, size_t *end) {
    if (grid > n || n - grid < 8)
        return -1;
    unsigned cols = half_word(b + grid), rows = half_word(b + grid + 2), width = half_word(b + grid + 4),
             height = half_word(b + grid + 6);
    Layout layout;
    const bool laid = lay_tiles(width, height, &layout);
    const bool counted = laid && layout.nc == cols && layout.nr == rows;
    if (!counted || width > INST_PNG_MAX_SIDE || height > INST_PNG_MAX_SIDE)
        return -1;
    Exported e = {.tag = tag, .width = width, .height = height, .pad_unit = tag ? 1 : 3};
    e.pad_width = pad_columns(&layout, width);
    e.canvas = calloc((size_t)width * height, 4);
    e.pad = calloc(e.pad_width * height * e.pad_unit + 1, 1);
    size_t pos = grid + 8;
    bool good = e.canvas && e.pad;
    for (size_t r = 0; good && r < layout.nr; ++r)
        for (size_t c = 0; good && c < layout.nc; ++c)
            good = export_tile(&e, b, n, &pos, &layout, c, r);
    int result = -1;
    if (good) {
        result = write_frame(&e, file);
        *end = pos;
    }
    free(e.canvas);
    free(e.pad);
    free(e.zeros);
    return result;
}

void inst_world_sprite_files_free(InstWorldSpriteFiles *files) {
    for (size_t i = 0; files->file && i < files->frames; ++i)
        free(files->file[i].data);
    free(files->file);
    free(files->tags);
    *files = (InstWorldSpriteFiles){0};
}

/* The frame count of a bundle whose head and entry table fit, else 0. */
static size_t bundle_frames(const uint8_t *bundle, size_t size) {
    if (size < 8 || word(bundle + 4))
        return 0;
    const size_t frames = half_word(bundle);
    const bool counted = frames && frames <= SPRITE_FRAMES;
    return counted && size - 8 >= 8 * frames ? frames : 0;
}

/* True for an entry of a known kind whose grid starts at pos. */
static bool entry_at(const uint8_t *entry, size_t pos) {
    const bool reserved = entry[5] || entry[6] || entry[7];
    return entry[4] <= 1 && !reserved && word(entry) == pos;
}

int inst_world_sprite_export(const uint8_t *bundle, size_t size, InstWorldSpriteFiles *out) {
    *out = (InstWorldSpriteFiles){0};
    const size_t frames = bundle_frames(bundle, size);
    if (!frames)
        return -1;
    out->id = (uint16_t)half_word(bundle + 2);
    size_t pos = 8 + 8 * frames;
    out->tags = calloc(frames, 1);
    out->file = calloc(frames, sizeof *out->file);
    if (!out->tags || !out->file)
        goto fail;
    out->frames = frames;
    for (size_t f = 0; f < frames; ++f) {
        const uint8_t *entry = bundle + 8 + 8 * f;
        if (!entry_at(entry, pos))
            goto fail;
        out->tags[f] = entry[4];
        if (sprite_frame_export(bundle, size, pos, entry[4], &out->file[f], &pos))
            goto fail;
    }
    if (pos != size)
        goto fail;
    return 0;
fail:
    inst_world_sprite_files_free(out);
    return -1;
}

/* A frame being imported. */
typedef struct {
    const InstPng *image;
    const uint8_t *flags, *pad;
    unsigned tag;
    size_t pad_width, pad_unit, channels;
} Imported;

/* Reads the private chunk: marks the pixels whose low colour bit is clear and finds the padding. */
static bool take_extra(const InstPng *image, unsigned tag, size_t pad_bytes, uint8_t *flags, const uint8_t **pad) {
    if (image->extra_size < 4)
        return false;
    const size_t zero_count = word(image->extra);
    const bool masked = tag && zero_count;
    if (zero_count > (image->extra_size - 4) / 4 || masked)
        return false;
    const size_t rest = image->extra_size - 4 - 4 * zero_count;
    if (rest != 0 && rest != pad_bytes)
        return false;
    for (size_t i = 0; i < zero_count; ++i) {
        size_t at = word(image->extra + 4 + 4 * i);
        if (at >= (size_t)image->width * image->height)
            return false;
        flags[at / 8] = (uint8_t)((unsigned)flags[at / 8] | 1U << (unsigned)(at % 8));
    }
    if (rest == pad_bytes && pad_bytes)
        *pad = image->extra + 4 + 4 * zero_count;
    return true;
}

/* The colour word and the 4 bit opacity of a pixel of the tiled frame. */
static void import_pixel(const Imported *in, size_t x, size_t y, unsigned *colour, unsigned *alpha) {
    const unsigned width = in->image->width;
    if (x < width) {
        const uint8_t *px = in->image->rows + (y * width + x) * in->channels;
        const unsigned full = in->channels == 4 ? px[3] : 255;
        size_t at = y * width + x;
        *colour = (unsigned)px[0] >> 3U << 11U | (unsigned)px[1] >> 3U << 6U | (unsigned)px[2] >> 3U << 1U |
                  (((unsigned)in->flags[at / 8] >> (unsigned)(at % 8) & 1U) ? 0U : 1U);
        *alpha = (full + 8) / 17;
    } else {
        const uint8_t *px = in->pad ? in->pad + (y * in->pad_width + (x - width)) * in->pad_unit : NULL;
        *alpha = px ? px[in->pad_unit - 1] : 0;
        *colour = px && !in->tag ? (unsigned)px[0] << 8U | (unsigned)px[1] : 0U;
    }
}

/* The tile of column c and row r, written to block. */
static void import_tile(const Imported *in, uint8_t *block, const Layout *layout, size_t c, size_t r) {
    const unsigned *wd = layout->wd, *ht = layout->ht;
    size_t area = (size_t)wd[c] * ht[r];
    put32(block, wd[c]);
    put32(block + 4, ht[r]);
    uint8_t *pixels = block + 8, *opacity = pixels + (in->tag ? 0 : area * 2);
    memset(opacity, 0, area / 2);
    for (size_t k = 0; k < area; ++k) {
        size_t x = c * SPRITE_TILE + k % wd[c], y = r * SPRITE_TILE + k / wd[c];
        unsigned colour, alpha;
        import_pixel(in, x, y, &colour, &alpha);
        if (!in->tag) {
            pixels[2 * k] = (uint8_t)(colour >> 8U);
            pixels[2 * k + 1] = (uint8_t)colour;
        }
        const unsigned nib = alpha > 15U ? 15U : alpha;
        opacity[k >> 1U] = (uint8_t)((unsigned)opacity[k >> 1U] | (k & 1U ? nib : nib << 4U));
    }
}

/* The grid bytes of a frame: header and tiles. */
static uint8_t *import_grid(const Imported *in, const Layout *layout, size_t *size) {
    size_t total = 8;
    for (size_t r = 0; r < layout->nr; ++r)
        for (size_t c = 0; c < layout->nc; ++c) {
            size_t area = (size_t)layout->wd[c] * layout->ht[r];
            total += 8 + tile_size(in->tag, area);
        }
    uint8_t *grid = malloc(total);
    if (!grid)
        return NULL;
    const unsigned width = in->image->width, height = in->image->height;
    size_t pos = 8;
    grid[0] = (uint8_t)(layout->nc >> 8U);
    grid[1] = (uint8_t)layout->nc;
    grid[2] = (uint8_t)(layout->nr >> 8U);
    grid[3] = (uint8_t)layout->nr;
    grid[4] = (uint8_t)(width >> 8U);
    grid[5] = (uint8_t)width;
    grid[6] = (uint8_t)(height >> 8U);
    grid[7] = (uint8_t)height;
    for (size_t r = 0; r < layout->nr; ++r)
        for (size_t c = 0; c < layout->nc; ++c) {
            import_tile(in, grid + pos, layout, c, r);
            pos += 8 + tile_size(in->tag, (size_t)layout->wd[c] * layout->ht[r]);
        }
    *size = total;
    return grid;
}

/* True for an 8 bit colour picture. */
static bool true_colour(const InstPng *image) {
    const bool coloured = image->type == INST_PNG_RGBA || image->type == INST_PNG_RGB;
    return coloured && image->depth == 8;
}

/* One frame's grid bytes from its PNG, in a new buffer. */
static int sprite_frame_import(const InstWorldFile *file, unsigned tag, uint8_t **out, size_t *out_size) {
    InstPng image;
    *out = NULL;
    if (inst_png_read(file->data, file->size, &image))
        return -1;
    int result = -1;
    uint8_t *flags = NULL;
    unsigned width = image.width, height = image.height;
    Layout layout;
    const bool laid = lay_tiles(width, height, &layout);
    if (!true_colour(&image) || !laid)
        goto done;
    Imported in = {.image = &image, .tag = tag, .pad_width = pad_columns(&layout, width), .pad_unit = tag ? 1 : 3};
    in.channels = image.type == INST_PNG_RGBA ? 4 : 3;
    const size_t pad_bytes = in.pad_width * height * in.pad_unit;
    flags = calloc((size_t)width * height / 8 + 1, 1);
    if (!flags)
        goto done;
    if (image.extra && !take_extra(&image, tag, pad_bytes, flags, &in.pad))
        goto done;
    in.flags = flags;
    *out = import_grid(&in, &layout, out_size);
    result = *out ? 0 : -1;
done:
    free(flags);
    inst_png_free(&image);
    return result;
}

int inst_world_sprite_import(const InstWorldSpriteFiles *in, uint8_t **bundle, size_t *size) {
    *bundle = NULL;
    *size = 0;
    const bool counted = in->frames && in->frames <= SPRITE_FRAMES;
    if (!counted || !in->file || !in->tags)
        return -1;
    uint8_t **grids = (uint8_t **)calloc(in->frames, sizeof *grids);
    size_t *sizes = calloc(in->frames, sizeof *sizes), total = 8 + 8 * in->frames;
    int result = -1;
    if (!grids || !sizes)
        goto done;
    for (size_t f = 0; f < in->frames; ++f) {
        if (in->tags[f] > 1 || sprite_frame_import(&in->file[f], in->tags[f], &grids[f], &sizes[f]))
            goto done;
        total += sizes[f];
    }
    uint8_t *out = calloc(total, 1);
    if (!out)
        goto done;
    out[0] = (uint8_t)(in->frames >> 8U);
    out[1] = (uint8_t)in->frames;
    out[2] = (uint8_t)((unsigned)in->id >> 8U);
    out[3] = (uint8_t)in->id;
    size_t pos = 8 + 8 * in->frames;
    for (size_t f = 0; f < in->frames; ++f) {
        put32(out + 8 + 8 * f, (uint32_t)pos);
        out[8 + 8 * f + 4] = in->tags[f];
        memcpy(out + pos, grids[f], sizes[f]);
        pos += sizes[f];
    }
    *bundle = out;
    *size = total;
    result = 0;
done:
    for (size_t f = 0; grids && f < in->frames; ++f)
        free(grids[f]);
    free((void *)grids);
    free(sizes);
    return result;
}

/* Counts one texture entry of the world. */
static void audit_texture(const uint8_t *entry, size_t entry_size, InstWorldAudit *audit) {
    uint8_t *owned;
    size_t unpacked;
    const uint8_t *block = inst_rnc_unpack_block(entry, entry_size, &owned, &unpacked);
    InstWorldTexture texture;
    if (block && !inst_world_texture_shape(block, unpacked, &texture)) {
        audit->textures_read++;
        if (texture.format < INST_WORLD_FORMATS)
            audit->formats[texture.format]++;
        audit->frames += texture.frames;
        audit->palettes += texture.palettes;
    }
    free(owned);
}

/* Counts one sprite entry of the world. */
static void audit_sprite(const uint8_t *entry, size_t entry_size, InstWorldAudit *audit) {
    int w, h;
    uint8_t *pixels = inst_sprite_decode_bundle(entry, entry_size, 0, &w, &h);
    if (!pixels)
        return;
    free(pixels);
    audit->sprites_read++;
    uint8_t *owned;
    size_t unpacked;
    const uint8_t *bundle = inst_rnc_unpack_block(entry, entry_size, &owned, &unpacked);
    if (bundle && unpacked >= 2)
        audit->sprite_frames += (size_t)bundle[0] << 8U | (size_t)bundle[1];
    free(owned);
}

int inst_world_audit(const uint8_t *world, size_t size, InstWorldAudit *audit) {
    *audit = (InstWorldAudit){0};
    if (size < 8)
        return -1;
    size_t groups = section_count(world, size);
    const uint8_t *textures, *sprites;
    size_t textures_size, sprites_size;
    if (groups <= INST_WORLD_GROUP_SPRITES || !section(world, size, INST_WORLD_GROUP_TEXTURES, &textures, &textures_size) ||
        !section(world, size, INST_WORLD_GROUP_SPRITES, &sprites, &sprites_size))
        return -1;
    audit->textures = section_count(textures, textures_size);
    for (size_t i = 0; i < audit->textures; ++i) {
        const uint8_t *entry;
        size_t entry_size;
        if (!section(textures, textures_size, i, &entry, &entry_size))
            continue;
        if (!entry_size)
            audit->textures_empty++;
        else
            audit_texture(entry, entry_size, audit);
    }
    audit->sprites = section_count(sprites, sprites_size);
    for (size_t i = 0; i < audit->sprites; ++i) {
        const uint8_t *entry;
        size_t entry_size;
        if (section(sprites, sprites_size, i, &entry, &entry_size) && entry_size)
            audit_sprite(entry, entry_size, audit);
    }
    return 0;
}
