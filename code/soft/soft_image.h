/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The images that the software picture samples. The pixels of a texture stay where the
 * renderer has them (renderer/r_public.h keeps them in place until the next set), so a set holds
 * its smaller levels alone: a third of the bytes of the textures.
 */
#ifndef SOFT_IMAGE_H
#define SOFT_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#include "renderer/r_public.h"

/** The levels of an image whose sides fill 32 bits, so every image has room for its own. */
enum { SOFT_LEVELS = 32 };

/** One size of an image. */
typedef struct SoftLevel {
    const uint8_t *texels; /* RGBA8 from the top left */
    uint32_t width, height;
} SoftLevel;

/** An image in all its sizes. */
typedef struct SoftImage {
    SoftLevel level[SOFT_LEVELS];
    uint32_t levels;
    bool masked;      /* each side is a power of two, so a mask repeats it */
    uint8_t *smaller; /* the texels of every level but the first, nullptr without any */
    uint64_t serial;  /* R_Texture.serial */
} SoftImage;

/** A picture of pixels, 0xAABBGGRR, rows from the top. */
typedef struct SoftPicture {
    uint32_t *pixels;
    uint32_t width, height;
} SoftPicture;

/** The textures of a frame, at their places in the table of the renderer. */
typedef struct SoftImages {
    SoftImage *set;
    size_t count;
    uint64_t made, bytes; /* the textures taken since the start, and the bytes of all levels now */
} SoftImages;

/**
 * Lays an image of one level over pixels.
 * @param texels RGBA8 pixels from the top left, which outlive the image.
 * @param width Width.
 * @param height Height.
 * @return The image, which owns nothing.
 */
SoftImage Soft_ImageOver(const uint8_t *texels, uint32_t width, uint32_t height);

/**
 * Lays an image over some rows of a picture, all of it over the whole picture. Each pixel takes the
 * texel under its middle.
 * @param from The image, at any size.
 * @param onto The picture.
 * @param first The first row.
 * @param end The row after the last one.
 */
void Soft_ImageLay(const SoftLevel *from, const SoftPicture *onto, uint32_t first, uint32_t end);

/**
 * Replaces the set. The smaller levels of a texture whose serial did not change stay.
 * @param images The set, zero before the first call.
 * @param mesh The mesh whose textures are the new set.
 * @param keep How many textures at the start stay, whatever their serial is.
 * @return False without memory, for a side that is none and for more kept textures than there are.
 * The set is then as it was.
 */
[[nodiscard]] bool Soft_ImagesTake(SoftImages *images, const R_Mesh *mesh, size_t keep);

/**
 * Frees a set and leaves it zero.
 * @param images The set.
 */
void Soft_ImagesFree(SoftImages *images);

#endif
