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
    size_t ctl, ctl_size, book;          /* an "adpcm" sample's codebook: the control container's place in the slice and
                                            its length, and the book's offset within the container */
    size_t head;                         /* a "sequence" song's header bytes, which come before its sequence */
} InstPayload;

/* Derive physical payloads from the tables preceding the image or sample data.
 * The compact index contains those same tables with payloads omitted. */
InstPayload *inst_payloads(const InstPackSlice *slice, const uint8_t *data, size_t available,
                           size_t *count);

/* The music bank file of the audio slice: the instruments of bank 0 of the first file of the control container, packed by
 * inst_al_bank_pack, whose sample ids are the starts of the "adpcm" payloads. data is the slice's bytes. Returns 0 and a
 * malloc'd buffer the caller frees, or -1 for a slice whose container does not read as a music bank. */
int inst_music_bank(const InstPackSlice *slice, const uint8_t *data, size_t available, uint8_t **out, size_t *size);

/* The codebook of an "adpcm" payload, read from the tables in data (the slice's bytes or its index, which agree up to
 * the first payload). book receives np * 16 host order halfwords, at most 256. 0 on success. */
int inst_payload_book(const uint8_t *data, size_t available, const InstPayload *payload, int16_t book[256], int *np);
#endif
