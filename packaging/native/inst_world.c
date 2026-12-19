/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_sprite.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static void put32(uint8_t *p, uint32_t v);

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
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

/* The words of a pack's table, count then count + 1 offsets, rounded up to 8 bytes: the first section starts there. */
static size_t pack_header_bytes(size_t count) {
    return (4 * (count + 2) + 7) & ~(size_t)7;
}

size_t inst_world_pack_write(const uint8_t *const *sections, const size_t *sizes, size_t count, uint8_t *out) {
    size_t at = pack_header_bytes(count);
    memset(out, 0, at);
    put32(out, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        put32(out + 4 + 4 * i, (uint32_t)at);
        if (sizes[i])
            memcpy(out + at, sections[i], sizes[i]);
        at += sizes[i];
    }
    put32(out + 4 + 4 * count, (uint32_t)at);
    return at;
}

/* 1 when the pack equals what inst_world_pack_write gives for its own sections, 0 when not, -1 when it is no pack. */
static int pack_rewrites(const uint8_t *pack, size_t size) {
    size_t count = section_count(pack, size);
    if (!count || count > 4096)
        return -1;
    const uint8_t *sections[4096];
    size_t sizes[4096];
    for (size_t i = 0; i < count; ++i)
        if (!section(pack, size, i, &sections[i], &sizes[i]))
            return -1;
    size_t total = pack_header_bytes(count);
    for (size_t i = 0; i < count; ++i)
        total += sizes[i];
    uint8_t *again = malloc(total);
    if (!again)
        return -1;
    size_t written = inst_world_pack_write(sections, sizes, count, again);
    int same = written == size && !memcmp(again, pack, size);
    free(again);
    return same;
}

int inst_world_texture_rebuilds(const uint8_t *block, size_t size) {
    InstWorldTexture shape;
    if (inst_world_texture_shape(block, size, &shape))
        return -1;
    const uint8_t *frames, *palettes;
    size_t frames_size, palettes_size;
    int top = pack_rewrites(block, size);
    if (top < 0 || !section(block, size, 1, &frames, &frames_size))
        return -1;
    int inner = pack_rewrites(frames, frames_size);
    int colours = 1;
    if (section_count(block, size) >= 3 && section(block, size, 2, &palettes, &palettes_size) && palettes_size >= 8)
        colours = pack_rewrites(palettes, palettes_size);
    if (inner < 0 || colours < 0)
        return -1;
    return top && inner && colours;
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
    texture->format = info[0];
    texture->width = 1u << (info[2] < 9 ? info[2] : 9);
    texture->height = 1u << (info[3] < 9 ? info[3] : 9);
    texture->frames = frame_count;
    texture->frame_bytes = first_size;
    if (section_count(block, size) >= 3 && section(block, size, 2, &palettes, &palettes_size) && palettes_size >= 8)
        texture->palettes = section_count(palettes, palettes_size);
    size_t pixels = (size_t)texture->width * texture->height;
    switch (texture->format) {
    case 0:
    case 5: return first_size >= pixels ? 0 : -1;
    case 1:
    case 3: return first_size >= (size_t)((texture->width + 1) / 2) * texture->height ? 0 : -1;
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

static uint8_t widen(unsigned five) {
    return (uint8_t)(five << 3 | five >> 2);
}

/* A palette entry of 2 bytes as red, green, blue and alpha: 5551 colour, or for format 3 an intensity and an alpha. */
static void entry_rgba(unsigned format, const uint8_t *p, uint8_t rgba[4]) {
    unsigned v = (unsigned)p[0] << 8 | p[1];
    if (format == 3) {
        rgba[0] = rgba[1] = rgba[2] = (uint8_t)(v >> 8);
        rgba[3] = (uint8_t)v;
    } else {
        rgba[0] = widen(v >> 11 & 31);
        rgba[1] = widen(v >> 6 & 31);
        rgba[2] = widen(v >> 1 & 31);
        rgba[3] = v & 1 ? 255 : 0;
    }
}

static void rgba_entry(unsigned format, const uint8_t *c, unsigned alpha, uint8_t *p) {
    if (format == 3) {
        p[0] = c[0];
        p[1] = (uint8_t)alpha;
    } else {
        unsigned v = (unsigned)(c[0] >> 3) << 11 | (unsigned)(c[1] >> 3) << 6 | (unsigned)(c[2] >> 3) << 1 |
                     (alpha >= 128 ? 1u : 0u);
        p[0] = (uint8_t)(v >> 8);
        p[1] = (uint8_t)v;
    }
}

void inst_world_texture_files_free(InstWorldTextureFiles *files) {
    for (size_t i = 0; files->file && i < files->frames + files->palettes; ++i)
        free(files->file[i].data);
    free(files->file);
    *files = (InstWorldTextureFiles){0};
}

int inst_world_texture_export(const uint8_t *block, size_t size, InstWorldTextureFiles *out) {
    *out = (InstWorldTextureFiles){0};
    InstWorldTexture shape;
    const uint8_t *info, *frames, *palettes, *frame, *palette;
    size_t info_size, frames_size, palettes_size, frame_size, palette_size;
    if (inst_world_texture_shape(block, size, &shape) || inst_world_texture_rebuilds(block, size) != 1 ||
        (shape.format != 0 && shape.format != 1 && shape.format != 3) || section_count(block, size) != 3 ||
        !section(block, size, 0, &info, &info_size) || info_size != 8 || !section(block, size, 1, &frames, &frames_size) ||
        !section(block, size, 2, &palettes, &palettes_size) || !shape.palettes)
        return -1;
    unsigned depth = shape.format == 0 ? 8 : 4;
    size_t stride = inst_png_stride(shape.width, depth, INST_PNG_INDEXED);
    memcpy(out->info, info, 8);
    out->frames = shape.frames;
    out->palettes = shape.palettes;
    out->file = calloc(out->frames + out->palettes, sizeof *out->file);
    if (!out->file)
        goto fail;
    /* the first palette's colours show in the frame PNGs */
    if (!section(palettes, palettes_size, 0, &palette, &palette_size) || palette_size < 2 || palette_size % 2)
        goto fail;
    size_t shown = palette_size / 2 < (size_t)1 << depth ? palette_size / 2 : (size_t)1 << depth;
    for (size_t i = 0; i < out->frames; ++i) {
        InstPng image = {.width = shape.width, .height = shape.height, .depth = (uint8_t)depth,
                         .type = INST_PNG_INDEXED, .stride = stride, .palette_count = shown, .alpha_count = shown};
        if (!section(frames, frames_size, i, &frame, &frame_size) || frame_size != stride * shape.height)
            goto fail;
        image.rows = (uint8_t *)(uintptr_t)frame;
        for (size_t c = 0; c < shown; ++c) {
            uint8_t rgba[4];
            entry_rgba(shape.format, palette + 2 * c, rgba);
            memcpy(image.palette + 3 * c, rgba, 3);
            image.alpha[c] = rgba[3];
        }
        if (inst_png_write(&image, &out->file[i].data, &out->file[i].size))
            goto fail;
    }
    for (size_t i = 0; i < out->palettes; ++i) {
        if (!section(palettes, palettes_size, i, &palette, &palette_size) || palette_size < 2 || palette_size % 2 ||
            palette_size / 2 > INST_PNG_MAX_SIDE)
            goto fail;
        size_t entries = palette_size / 2;
        uint8_t *strip = malloc(4 * entries);
        if (!strip)
            goto fail;
        for (size_t c = 0; c < entries; ++c)
            entry_rgba(shape.format, palette + 2 * c, strip + 4 * c);
        InstPng image = {.width = (uint32_t)entries, .height = 1, .depth = 8, .type = INST_PNG_RGBA,
                         .stride = 4 * entries, .rows = strip};
        int bad = inst_png_write(&image, &out->file[out->frames + i].data, &out->file[out->frames + i].size);
        free(strip);
        if (bad)
            goto fail;
    }
    return 0;
fail:
    inst_world_texture_files_free(out);
    return -1;
}

int inst_world_texture_import(const InstWorldTextureFiles *in, uint8_t **block, size_t *size) {
    *block = NULL;
    *size = 0;
    unsigned format = in->info[0], depth = format == 0 ? 8 : 4;
    unsigned width = 1u << (in->info[2] < 9 ? in->info[2] : 9), height = 1u << (in->info[3] < 9 ? in->info[3] : 9);
    size_t stride = inst_png_stride(width, depth, INST_PNG_INDEXED);
    if ((format != 0 && format != 1 && format != 3) || !in->frames || !in->palettes || !in->file)
        return -1;
    uint8_t **frame_data = calloc(in->frames, sizeof *frame_data), **palette_data = calloc(in->palettes, sizeof *palette_data);
    size_t *frame_sizes = calloc(in->frames, sizeof *frame_sizes), *palette_sizes = calloc(in->palettes, sizeof *palette_sizes);
    uint8_t *frame_pack = NULL, *palette_pack = NULL;
    int result = -1;
    size_t frame_total = pack_header_bytes(in->frames), palette_total = pack_header_bytes(in->palettes);
    if (!frame_data || !palette_data || !frame_sizes || !palette_sizes)
        goto done;
    for (size_t i = 0; i < in->frames; ++i) {
        InstPng image;
        if (inst_png_read(in->file[i].data, in->file[i].size, &image))
            goto done;
        int fits = image.type == INST_PNG_INDEXED && image.depth == depth && image.width == width && image.height == height;
        if (fits) {
            frame_sizes[i] = stride * height;
            frame_data[i] = malloc(frame_sizes[i]);
            if (frame_data[i])
                memcpy(frame_data[i], image.rows, frame_sizes[i]);
        }
        inst_png_free(&image);
        if (!fits || !frame_data[i])
            goto done;
        frame_total += frame_sizes[i];
    }
    for (size_t i = 0; i < in->palettes; ++i) {
        InstPng image;
        if (inst_png_read(in->file[in->frames + i].data, in->file[in->frames + i].size, &image))
            goto done;
        int fits = (image.type == INST_PNG_RGBA || image.type == INST_PNG_RGB) && image.depth == 8 && image.height == 1;
        if (fits) {
            size_t channels = image.type == INST_PNG_RGBA ? 4 : 3;
            palette_sizes[i] = 2 * (size_t)image.width;
            palette_data[i] = malloc(palette_sizes[i]);
            for (size_t c = 0; palette_data[i] && c < image.width; ++c) {
                const uint8_t *px = image.rows + channels * c;
                rgba_entry(format, px, channels == 4 ? px[3] : 255, palette_data[i] + 2 * c);
            }
        }
        inst_png_free(&image);
        if (!fits || !palette_data[i])
            goto done;
        palette_total += palette_sizes[i];
    }
    frame_pack = malloc(frame_total);
    palette_pack = malloc(palette_total);
    if (!frame_pack || !palette_pack)
        goto done;
    size_t frame_pack_size = inst_world_pack_write((const uint8_t *const *)frame_data, frame_sizes, in->frames, frame_pack);
    size_t palette_pack_size =
        inst_world_pack_write((const uint8_t *const *)palette_data, palette_sizes, in->palettes, palette_pack);
    const uint8_t *top[3] = {in->info, frame_pack, palette_pack};
    size_t top_sizes[3] = {8, frame_pack_size, palette_pack_size};
    *block = malloc(pack_header_bytes(3) + 8 + frame_pack_size + palette_pack_size);
    if (!*block)
        goto done;
    *size = inst_world_pack_write(top, top_sizes, 3, *block);
    result = 0;
done:
    for (size_t i = 0; i < in->frames && frame_data; ++i)
        free(frame_data[i]);
    for (size_t i = 0; i < in->palettes && palette_data; ++i)
        free(palette_data[i]);
    free(frame_data);
    free(palette_data);
    free(frame_sizes);
    free(palette_sizes);
    free(frame_pack);
    free(palette_pack);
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
            if (inst_world_texture_rebuilds(block, unpacked) == 1)
                audit->rebuilt_exact++;
            else
                audit->rebuilt_other++;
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
            audit->sprite_frames += (size_t)bundle[0] << 8 | bundle[1];
        free(owned);
    }
    return 0;
}
