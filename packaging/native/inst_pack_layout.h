/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The layout of an open runtime pack. inst_assets.c owns it, and a test builds one over memory.
 */
#ifndef INST_PACK_LAYOUT_H
#define INST_PACK_LAYOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "packaging/native/inst.h"

/* One run of a member's bytes: bytes of the member's index file (a gap between payloads), or one payload file. */
typedef struct {
    size_t start, size;
    size_t gap; /* where in the tables file the gap's bytes begin */
    const char *kind; /* the payload file's kind folder, NULL for a gap */
    size_t ordinal;   /* the payload file's number among its kind */
    const uint8_t *data; /* the bytes of a texture decoded from its PNG, NULL for a gap or a raw payload file */
    bool zero;           /* a void range: the world descriptor holds its bytes as PNG files, it reads as zeros */
    bool edit;           /* an ADPCM sample decoded from its WAV file: the stored digest has it as zeros */
} InstPackSegment;

/* A 32 bit word of a member the pack serves in place of the stored one, big endian, at an offset within the member. */
typedef struct {
    size_t at;
    uint32_t value;
} InstPackPatch;

/* A member's bytes live on disk and are read when asked for: a whole file (path), or the gaps of an index file with
 * the payload files between them (segments). Only a member that a fix up or a retain wrote into memory holds data. */
typedef struct {
    size_t offset, size;
    uint8_t *data;
    char path[INST_PATH]; /* the product file, or the media folder holding index and payloads */
    uint8_t *index;
    InstPackSegment *segments;
    size_t segment_count;
    uint8_t **blobs; /* the textures decoded from PNG files, which the segments point into */
    size_t blob_count;
    int fd; /* a product file kept open for the pack's life: the game reads the pack all through a run */
    bool has_fd;
    InstPackPatch *patches; /* ascending by place, applied to what a read gives (not to the digest) */
    size_t patch_count;
} InstPackMember;

struct InstPack {
    InstManifest manifest;
    bool split;
    InstPackMember members[INST_MAX_MEMBERS];
    size_t count;      /* the members held, the overlay one last when there is one */
    size_t file_count; /* the members of pack.json's file list: the ones the cartridge map ranges name */
    const InstDump *dump;
    InstWorldRange *ranges; /* the converted entries as the overlay serves them */
    size_t range_count;
    size_t overlay_bytes;
    char dir[INST_PATH]; /* the folder the pack was opened from */
};

#endif
