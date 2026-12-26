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

int inst_world_texture_shape(const uint8_t *block, size_t size, InstWorldTexture *texture) {
    const uint8_t *info, *frames, *palettes;
    size_t info_size, frames_size, palettes_size;
    *texture = (InstWorldTexture){0};
    if (section_count(block, size) < 2 || !section(block, size, 0, &info, &info_size) || info_size < 4 ||
        !section(block, size, 1, &frames, &frames_size))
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
    size_t pixels = (size_t)texture->width * texture->height;
    switch (texture->format) {
    case 0: return first_size >= pixels ? 0 : -1;
    case 1:
    case 3:
    case 5: return first_size >= (size_t)((texture->width + 1) / 2) * texture->height ? 0 : -1;
    case 2: return first_size >= pixels * 4 ? 0 : -1;
    case 4: return first_size >= pixels * 2 ? 0 : -1;
    default: return -1;
    }
}

int inst_world_texture_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **block,
                             size_t *block_size) {
    const uint8_t *textures, *entry;
    size_t textures_size, entry_size;
    *owned = NULL;
    if (section_count(world, size) <= INST_WORLD_GROUP_SPRITES ||
        !section(world, size, INST_WORLD_GROUP_TEXTURES, &textures, &textures_size) ||
        !section(textures, textures_size, index, &entry, &entry_size) || !entry_size)
        return -1;
    *block = inst_rnc_unpack_block(entry, entry_size, owned, block_size);
    return *block ? 0 : -1;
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
    const uint8_t *directory, *entry;
    size_t directory_size, entry_size;
    *owned = NULL;
    if (section_count(world, size) <= group || !section(world, size, group, &directory, &directory_size) ||
        !section(directory, directory_size, index, &entry, &entry_size) || !entry_size)
        return -1;
    *bytes = inst_rnc_unpack_block(entry, entry_size, owned, length);
    return *bytes ? 0 : -1;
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

int inst_world_texture_rgba(const uint8_t *block, size_t size, size_t frame, size_t palette, InstWorldImage *out) {
    static const uint8_t bits[6] = {8, 4, 32, 4, 16, 4};
    static const bool paletted[6] = {true, true, false, true, false, false};
    const uint8_t *info, *frames, *texels, *palettes, *colours = NULL;
    size_t info_size, frames_size, texel_size, palettes_size, colour_size = 0;
    *out = (InstWorldImage){0};
    if (section_count(block, size) < 2 || !section(block, size, 0, &info, &info_size) || info_size < 4 ||
        info[0] > 5 || !section(block, size, 1, &frames, &frames_size) ||
        !section(frames, frames_size, frame, &texels, &texel_size))
        return -1;
    const unsigned format = info[0];
    unsigned log2_w, log2_h;
    sampled_size(info, &log2_w, &log2_h);
    const size_t w = (size_t)1 << log2_w, h = (size_t)1 << log2_h, row = (bits[format] * w + 7) / 8;
    if (texel_size < row * h)
        return -1;
    if (paletted[format] && (section_count(block, size) < 3 || !section(block, size, 2, &palettes, &palettes_size) ||
                             !section(palettes, palettes_size, palette, &colours, &colour_size) || colour_size < 2))
        return -1;
    uint8_t *rgba = malloc(w * h * 4);
    if (!rgba)
        return -1;
    const bool tmem = format == 4 || format == 5;
    for (size_t y = 0; y < h; ++y) {
        const size_t swap = tmem && (y & 1U) ? 4 : 0;
        for (size_t x = 0; x < w; ++x) {
            uint8_t *o = rgba + 4 * (y * w + x);
            unsigned index;
            switch (format) {
            case 2:
                memcpy(o, texels + y * row + 4 * x, 4);
                continue;
            case 4: {
                const size_t at = (y * row + 2 * x) ^ swap;
                rgba16((unsigned)texels[at] << 8U | (unsigned)texels[at + 1], o);
                continue;
            }
            case 5: {
                const uint8_t b = texels[(y * row + x / 2) ^ swap];
                const unsigned n = x & 1U ? (unsigned)b & 15U : (unsigned)b >> 4U;
                memset(o, (int)(n << 4U | n), 4);
                continue;
            }
            case 0:
                index = texels[y * row + x];
                break;
            default: /* CI4, the high nibble first */
                index = x & 1U ? (unsigned)texels[y * row + x / 2] & 15U : (unsigned)texels[y * row + x / 2] >> 4U;
                break;
            }
            if (2u * index + 1u >= colour_size) { /* past a short palette: transparent black */
                memset(o, 0, 4);
                continue;
            }
            const uint8_t *c = colours + (size_t)2 * index;
            if (format == 3) { /* IA16 colours: intensity then alpha */
                o[0] = o[1] = o[2] = c[0];
                o[3] = c[1];
            } else {
                rgba16((unsigned)c[0] << 8U | (unsigned)c[1], o);
            }
        }
    }
    *out = (InstWorldImage){(uint32_t)w, (uint32_t)h, rgba};
    return 0;
}

int inst_world_sprite_block(const uint8_t *world, size_t size, size_t index, uint8_t **owned, const uint8_t **bundle,
                            size_t *bundle_size) {
    const uint8_t *sprites, *entry;
    size_t sprites_size, entry_size;
    *owned = NULL;
    if (section_count(world, size) <= INST_WORLD_GROUP_SPRITES ||
        !section(world, size, INST_WORLD_GROUP_SPRITES, &sprites, &sprites_size) ||
        !section(sprites, sprites_size, index, &entry, &entry_size) || !entry_size)
        return -1;
    *bundle = inst_rnc_unpack_block(entry, entry_size, owned, bundle_size);
    return *bundle ? 0 : -1;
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

/* One frame's grid: header, then each tile as its width, height, colour words (kind 0) and opacity nibbles. Returns the
 * file of the frame and the position after the grid. */
static int sprite_frame_export(const uint8_t *b, size_t n, size_t grid, unsigned tag, InstWorldFile *file, size_t *end) {
    unsigned wd[SPRITE_TILES], ht[SPRITE_TILES];
    if (grid > n || n - grid < 8)
        return -1;
    unsigned cols = half_word(b + grid), rows = half_word(b + grid + 2), width = half_word(b + grid + 4),
             height = half_word(b + grid + 6);
    size_t nc = tile_widths(width, wd), nr = tile_heights(height, ht);
    if (!nc || !nr || nc != cols || nr != rows || width > INST_PNG_MAX_SIDE || height > INST_PNG_MAX_SIDE)
        return -1;
    size_t tiled = 0, pad_width, pad_unit = tag ? 1 : 3, pos = grid + 8, zero_count = 0, zero_cap = 0;
    for (size_t c = 0; c < nc; ++c)
        tiled += wd[c];
    pad_width = tiled - width;
    uint8_t *canvas = calloc((size_t)width * height, 4), *pad = calloc(pad_width * height * pad_unit + 1, 1);
    uint32_t *zeros = NULL;
    int result = -1;
    bool padded = false;
    if (!canvas || !pad)
        goto done;
    for (size_t r = 0; r < nr; ++r)
        for (size_t c = 0; c < nc; ++c) {
            if (n - pos < 8 || word(b + pos) != wd[c] || word(b + pos + 4) != ht[r])
                goto done;
            size_t area = (size_t)wd[c] * ht[r], bytes = tag ? area / 2 : area * 2 + area / 2;
            if (bytes > n - pos - 8)
                goto done;
            const uint8_t *pixels = b + pos + 8, *opacity = pixels + (tag ? 0 : area * 2);
            for (size_t k = 0; k < area; ++k) {
                size_t x = c * SPRITE_TILE + k % wd[c], y = r * SPRITE_TILE + k / wd[c];
                unsigned alpha = k & 1U ? (unsigned)opacity[k >> 1U] & 15U : (unsigned)opacity[k >> 1U] >> 4U;
                unsigned colour = tag ? 0 : half_word(pixels + 2 * k);
                if (x < width) {
                    uint8_t *px = canvas + (y * width + x) * 4;
                    px[0] = tag ? 255 : widen(colour >> 11U & 31U);
                    px[1] = tag ? 255 : widen(colour >> 6U & 31U);
                    px[2] = tag ? 255 : widen(colour >> 1U & 31U);
                    px[3] = (uint8_t)(alpha * 17);
                    if (!tag && !(colour & 1U)) {
                        if (zero_count == zero_cap) {
                            zero_cap = zero_cap ? 2 * zero_cap : 64;
                            uint32_t *more = realloc(zeros, zero_cap * sizeof *zeros);
                            if (!more)
                                goto done;
                            zeros = more;
                        }
                        zeros[zero_count++] = (uint32_t)(y * width + x);
                    }
                } else {
                    uint8_t *px = pad + (y * pad_width + (x - width)) * pad_unit;
                    if (!tag) {
                        px[0] = (uint8_t)(colour >> 8U);
                        px[1] = (uint8_t)colour;
                    }
                    px[pad_unit - 1] = (uint8_t)alpha;
                    padded = padded || colour || alpha;
                }
            }
            pos += 8 + bytes;
        }
    InstPng image = {.width = width, .height = height, .depth = 8, .type = INST_PNG_RGBA, .stride = 4 * (size_t)width,
                     .rows = canvas};
    uint8_t *extra = NULL;
    if (zero_count || padded) {
        image.extra_size = 4 + 4 * zero_count + (padded ? pad_width * height * pad_unit : 0);
        extra = malloc(image.extra_size);
        if (!extra)
            goto done;
        put32(extra, (uint32_t)zero_count);
        for (size_t i = 0; i < zero_count; ++i)
            put32(extra + 4 + 4 * i, zeros[i]);
        if (padded)
            memcpy(extra + 4 + 4 * zero_count, pad, pad_width * height * pad_unit);
        image.extra = extra;
    }
    result = inst_png_write(&image, &file->data, &file->size);
    free(extra);
    *end = pos;
done:
    free(canvas);
    free(pad);
    free(zeros);
    return result;
}

void inst_world_sprite_files_free(InstWorldSpriteFiles *files) {
    for (size_t i = 0; files->file && i < files->frames; ++i)
        free(files->file[i].data);
    free(files->file);
    free(files->tags);
    *files = (InstWorldSpriteFiles){0};
}

int inst_world_sprite_export(const uint8_t *bundle, size_t size, InstWorldSpriteFiles *out) {
    *out = (InstWorldSpriteFiles){0};
    if (size < 8 || word(bundle + 4) || (size_t)half_word(bundle) == 0 || half_word(bundle) > SPRITE_FRAMES ||
        size - 8 < 8 * (size_t)half_word(bundle))
        return -1;
    out->id = (uint16_t)half_word(bundle + 2);
    size_t frames = half_word(bundle), pos = 8 + 8 * frames;
    out->tags = calloc(frames, 1);
    out->file = calloc(frames, sizeof *out->file);
    if (!out->tags || !out->file)
        goto fail;
    out->frames = frames;
    for (size_t f = 0; f < frames; ++f) {
        const uint8_t *entry = bundle + 8 + 8 * f;
        if (entry[4] > 1 || entry[5] || entry[6] || entry[7] || word(entry) != pos)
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

/* One frame's grid bytes from its PNG, in a new buffer. */
static int sprite_frame_import(const InstWorldFile *file, unsigned tag, uint8_t **out, size_t *out_size) {
    unsigned wd[SPRITE_TILES], ht[SPRITE_TILES];
    InstPng image;
    *out = NULL;
    if (inst_png_read(file->data, file->size, &image))
        return -1;
    int result = -1;
    uint8_t *flags = NULL, *grid = NULL;
    unsigned width = image.width, height = image.height;
    size_t nc = tile_widths(width, wd), nr = tile_heights(height, ht), tiled = 0;
    if ((image.type != INST_PNG_RGBA && image.type != INST_PNG_RGB) || image.depth != 8 || !nc || !nr)
        goto done;
    for (size_t c = 0; c < nc; ++c)
        tiled += wd[c];
    size_t pad_width = tiled - width, pad_unit = tag ? 1 : 3, pad_bytes = pad_width * height * pad_unit;
    size_t channels = image.type == INST_PNG_RGBA ? 4 : 3;
    size_t zero_count = 0;
    const uint8_t *pad = NULL;
    flags = calloc((size_t)width * height / 8 + 1, 1);
    if (!flags)
        goto done;
    if (image.extra) {
        if (image.extra_size < 4)
            goto done;
        zero_count = word(image.extra);
        if (zero_count > (image.extra_size - 4) / 4 || (tag && zero_count) || (image.extra_size - 4 - 4 * zero_count != 0 && image.extra_size - 4 - 4 * zero_count != pad_bytes))
            goto done;
        for (size_t i = 0; i < zero_count; ++i) {
            size_t at = word(image.extra + 4 + 4 * i);
            if (at >= (size_t)width * height)
                goto done;
            flags[at / 8] = (uint8_t)((unsigned)flags[at / 8] | 1U << (unsigned)(at % 8));
        }
        if (image.extra_size - 4 - 4 * zero_count == pad_bytes && pad_bytes)
            pad = image.extra + 4 + 4 * zero_count;
    }
    size_t total = 8;
    for (size_t r = 0; r < nr; ++r)
        for (size_t c = 0; c < nc; ++c) {
            size_t area = (size_t)wd[c] * ht[r];
            total += 8 + (tag ? area / 2 : area * 2 + area / 2);
        }
    grid = malloc(total);
    if (!grid)
        goto done;
    size_t pos = 8;
    grid[0] = (uint8_t)(nc >> 8U);
    grid[1] = (uint8_t)nc;
    grid[2] = (uint8_t)(nr >> 8U);
    grid[3] = (uint8_t)nr;
    grid[4] = (uint8_t)(width >> 8U);
    grid[5] = (uint8_t)width;
    grid[6] = (uint8_t)(height >> 8U);
    grid[7] = (uint8_t)height;
    for (size_t r = 0; r < nr; ++r)
        for (size_t c = 0; c < nc; ++c) {
            size_t area = (size_t)wd[c] * ht[r];
            put32(grid + pos, wd[c]);
            put32(grid + pos + 4, ht[r]);
            uint8_t *pixels = grid + pos + 8, *opacity = pixels + (tag ? 0 : area * 2);
            memset(opacity, 0, area / 2);
            for (size_t k = 0; k < area; ++k) {
                size_t x = c * SPRITE_TILE + k % wd[c], y = r * SPRITE_TILE + k / wd[c];
                unsigned colour = 0, alpha;
                if (x < width) {
                    const uint8_t *px = image.rows + (y * width + x) * channels;
                    alpha = channels == 4 ? px[3] : 255;
                    size_t at = y * width + x;
                    colour = (unsigned)px[0] >> 3U << 11U | (unsigned)px[1] >> 3U << 6U | (unsigned)px[2] >> 3U << 1U |
                             (((unsigned)flags[at / 8] >> (unsigned)(at % 8) & 1U) ? 0U : 1U);
                    alpha = (alpha + 8) / 17;
                } else {
                    const uint8_t *px = pad ? pad + (y * pad_width + (x - width)) * pad_unit : NULL;
                    alpha = px ? px[pad_unit - 1] : 0;
                    colour = px && !tag ? (unsigned)px[0] << 8U | (unsigned)px[1] : 0U;
                }
                if (!tag) {
                    pixels[2 * k] = (uint8_t)(colour >> 8U);
                    pixels[2 * k + 1] = (uint8_t)colour;
                }
                const unsigned nib = alpha > 15U ? 15U : alpha;
                opacity[k >> 1U] = (uint8_t)((unsigned)opacity[k >> 1U] | (k & 1U ? nib : nib << 4U));
            }
            pos += 8 + (tag ? area / 2 : area * 2 + area / 2);
        }
    *out = grid;
    *out_size = total;
    grid = NULL;
    result = 0;
done:
    free(flags);
    free(grid);
    inst_png_free(&image);
    return result;
}

int inst_world_sprite_import(const InstWorldSpriteFiles *in, uint8_t **bundle, size_t *size) {
    *bundle = NULL;
    *size = 0;
    if (!in->frames || in->frames > SPRITE_FRAMES || !in->file || !in->tags)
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
        if (!entry_size) {
            audit->textures_empty++;
            continue;
        }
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
    audit->sprites = section_count(sprites, sprites_size);
    for (size_t i = 0; i < audit->sprites; ++i) {
        const uint8_t *entry;
        size_t entry_size;
        int w, h;
        if (!section(sprites, sprites_size, i, &entry, &entry_size) || !entry_size)
            continue;
        uint8_t *pixels = inst_sprite_decode_bundle(entry, entry_size, 0, &w, &h);
        if (!pixels)
            continue;
        free(pixels);
        audit->sprites_read++;
        uint8_t *owned;
        size_t unpacked;
        const uint8_t *bundle = inst_rnc_unpack_block(entry, entry_size, &owned, &unpacked);
        if (bundle && unpacked >= 2)
            audit->sprite_frames += (size_t)bundle[0] << 8U | (size_t)bundle[1];
        free(owned);
    }
    return 0;
}
