/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_image.h"

#include <stdlib.h>
#include <string.h>

enum { TEXEL_BYTES = 4 };

/** The next smaller side. */
static uint32_t half_of(uint32_t side) {
    return side > 1u ? side / 2u : 1u;
}

SoftImage Soft_ImageOver(const uint8_t *texels, uint32_t width, uint32_t height) {
    return (SoftImage){.level = {{.texels = texels, .width = width, .height = height}},
                       .levels = 1,
                       .masked = (width & (width - 1u)) == 0 && (height & (height - 1u)) == 0};
}

/** Counts the bytes of every level but the first. */
static size_t smaller_bytes(uint32_t width, uint32_t height) {
    size_t bytes = 0;
    while (width > 1u || height > 1u) {
        width = half_of(width);
        height = half_of(height);
        bytes += (size_t)width * height * TEXEL_BYTES;
    }
    return bytes;
}

/** Makes a level out of the one above it. Each texel is the mean of the four that it covers. */
static void shrink(const SoftLevel *from, uint8_t *to, uint32_t width, uint32_t height) {
    const size_t right = from->width > 1u ? TEXEL_BYTES : 0;
    const size_t row = (size_t)from->width * TEXEL_BYTES;
    const size_t below = from->height > 1u ? row : 0;
    /* A side of one texel stays where it is, and any other goes two texels on. */
    for (size_t y = 0; y < height; y++)
        for (size_t x = 0; x < width; x++) {
            const uint8_t *at = from->texels + y * 2u * below + x * 2u * right;
            for (size_t c = 0; c < TEXEL_BYTES; c++) {
                const uint32_t sum =
                    (uint32_t)at[c] + at[right + c] + at[below + c] + at[below + right + c];
                *to++ = (uint8_t)((sum + 2u) / 4u);
            }
        }
}

/** Points the smaller levels into their bytes and fills them when asked. */
static void lay_levels(SoftImage *image, bool fill) {
    uint8_t *to = image->smaller;
    while (to != nullptr && image->levels < SOFT_LEVELS) {
        const SoftLevel *from = &image->level[image->levels - 1u];
        if (from->width == 1u && from->height == 1u)
            return;
        const uint32_t width = half_of(from->width);
        const uint32_t height = half_of(from->height);
        if (fill)
            shrink(from, to, width, height);
        image->level[image->levels++] = (SoftLevel){to, width, height};
        to += (size_t)width * height * TEXEL_BYTES;
    }
}

void Soft_ImageAddLevels(SoftImage *image) {
    const size_t bytes = smaller_bytes(image->level[0].width, image->level[0].height);
    if (bytes == 0)
        return;
    image->smaller = malloc(bytes);
    if (image->smaller != nullptr)
        lay_levels(image, true);
}

/** Takes one texture. The smaller levels come from the image it replaces when that holds the same
 * pixels. */
static bool take_image(SoftImage *image, const R_Texture *texture, const SoftImage *same) {
    if (texture->width == 0 || texture->height == 0)
        return false;
    *image = Soft_ImageOver(texture->rgba8, texture->width, texture->height);
    image->serial = texture->serial;
    const size_t bytes = smaller_bytes(texture->width, texture->height);
    if (bytes == 0)
        return true;
    image->smaller = same != nullptr ? same->smaller : malloc(bytes);
    lay_levels(image, same == nullptr);
    return image->smaller != nullptr;
}

/** True when a texture is the image that stands at its place already. */
static bool is_same(const SoftImage *image, const R_Texture *texture, bool kept) {
    const bool sized =
        image->level[0].width == texture->width && image->level[0].height == texture->height;
    const bool known = texture->serial != 0 && image->serial == texture->serial;
    const bool stays = kept || known;
    return sized && stays;
}

/** Frees the levels of a set that the other set does not hold at the same place, and the set. */
static void drop_set(SoftImage *set, size_t count, const SoftImage *stays, size_t stay_count) {
    for (size_t i = 0; set != nullptr && i < count; i++)
        if (i >= stay_count || set[i].smaller != stays[i].smaller)
            free(set[i].smaller);
    free(set);
}

bool Soft_ImagesTake(SoftImages *images, const R_Mesh *mesh, size_t keep) {
    const size_t count = mesh->texture_count;
    if (keep > count || keep > images->count)
        return false;
    SoftImage *set = calloc(count > 0 ? count : 1u, sizeof *set);
    if (set == nullptr)
        return false;
    uint64_t made = 0;
    uint64_t bytes = 0;
    for (size_t i = 0; i < count; i++) {
        const R_Texture *texture = &mesh->textures[i];
        const SoftImage *old = i < images->count ? &images->set[i] : nullptr;
        const SoftImage *same = old != nullptr && is_same(old, texture, i < keep) ? old : nullptr;
        if (!take_image(&set[i], texture, same)) {
            drop_set(set, count, images->set, images->count);
            return false;
        }
        made += same == nullptr;
        bytes += (uint64_t)texture->width * texture->height * TEXEL_BYTES +
                 smaller_bytes(texture->width, texture->height);
    }
    drop_set(images->set, images->count, set, count);
    *images = (SoftImages){.set = set, .count = count, .made = images->made + made, .bytes = bytes};
    return true;
}

void Soft_ImagesFree(SoftImages *images) {
    drop_set(images->set, images->count, nullptr, 0);
    *images = (SoftImages){0};
}
