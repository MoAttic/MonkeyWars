/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef INST_MEDIA_H
#define INST_MEDIA_H
#include "packaging/native/inst.h"

/* One run of the slice that lives in its own file. The kinds "image" and "image_palette" are one texture held as a
 * PNG: the image entry is the pixels and owns the file, the image_palette entry is its palette and has no file of its
 * own. They carry the texture's shape and name each other in partner, an index into the list. Every other kind is a
 * raw file named by its kind and number. */
typedef struct {
    size_t start, size;
    const char *kind;
    unsigned bits, width, height, colors; /* the texture's shape, for images and their palettes */
    size_t partner;                      /* the image's palette or the palette's image, (size_t)-1 for none */
} InstPayload;

/* Derive physical payloads from the tables preceding the image or sample data.
 * The compact index contains those same tables with payloads omitted. */
InstPayload *inst_payloads(const InstPackSlice *slice, const uint8_t *data, size_t available,
                           size_t *count);
#endif
