/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_sprite.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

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
            audit->sprite_frames += (size_t)bundle[0] << 8 | bundle[1];
        free(owned);
    }
    return 0;
}
