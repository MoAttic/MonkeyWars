/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PWTC_H
#define PWTC_H
/* Shared helpers: every input is generated here, no cartridge bytes anywhere. */
#include "code/qcommon/com_sha256.h"
#include "packaging/native/inst_sprite.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) check_that((condition), #condition)

static inline void check_that(bool condition, const char *description) {
    if (!condition) {
        (void)fprintf(stderr, "FAIL: %s\n", description);
        exit(EXIT_FAILURE);
    }
}

extern int pwtc_fill;          /* byte fresh allocations are filled with, -1 for none */
extern size_t pwtc_png_extras; /* rwPd buffers the wrapper released for inst_png_free */

typedef struct {
    ComSHA256 state;
} Digest;

static inline void digest_bytes(Digest *d, const void *bytes, size_t size) {
    Com_SHA256Update(&d->state, &size, sizeof size);
    if (size)
        Com_SHA256Update(&d->state, bytes, size);
}

static inline void digest_value(Digest *d, long long value) {
    digest_bytes(d, &value, sizeof value);
}

/* Runs a scenario with fresh memory full of 0xA5, then of 0x5A: the digests of all it saw must
 * agree. */
static inline void run_poisoned(void (*scenario)(Digest *)) {
    char text[2][65];
    const int fill[2] = {0xA5, 0x5A};
    for (int i = 0; i < 2; ++i) {
        Digest d;
        Com_SHA256Begin(&d.state);
        pwtc_fill = fill[i];
        scenario(&d);
        pwtc_fill = -1;
        Com_SHA256End(&d.state, text[i]);
    }
    CHECK(!strcmp(text[0], text[1]));
}

/* A heap copy of exactly size bytes, so that a read past the end is an ASan report. */
static inline uint8_t *exact_copy(const uint8_t *bytes, size_t size) {
    uint8_t *copy = malloc(size ? size : 1);
    if (!copy)
        abort();
    if (bytes && size)
        memcpy(copy, bytes, size);
    return copy;
}

static inline void put_be16(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 8u);
    p[1] = (uint8_t)v;
}

static inline void put_be32(uint8_t *p, uint32_t v) {
    put_be16(p, v >> 16u);
    put_be16(p + 2, v & 0xFFFFu);
}

static inline uint32_t noise(uint32_t *state) {
    *state = *state * 1664525u + 1013904223u;
    return *state >> 11u;
}

typedef struct {
    const uint8_t *bytes;
    size_t size;
} Part;

/* A big endian pack {count, count + 1 offsets, sections}. Returns its length. */
static inline size_t build_pack(uint8_t *out, const Part *parts, size_t count) {
    size_t at = 4 * (count + 2);
    put_be32(out, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        put_be32(out + 4 + 4 * i, (uint32_t)at);
        if (parts[i].size)
            memcpy(out + at, parts[i].bytes, parts[i].size);
        at += parts[i].size;
    }
    put_be32(out + 4 + 4 * count, (uint32_t)at);
    return at;
}

/* An RNC method 2 stream of literals only. out holds 18 + 2 * size + 2 bytes. Returns the stream's
 * length. */
static inline size_t build_rnc2(uint8_t *out, const uint8_t *in, size_t size) {
    uint8_t *packed = out + 18;
    size_t length = 0, slot = 0;
    unsigned free_bits = 0;
    for (size_t i = 0; i < 2 + 2 * size; ++i) {
        const int literal = i >= 2 && (i & 1u); /* two header bits, then a zero bit and its byte */
        if (literal) {
            packed[length++] = in[(i - 2) / 2];
            continue;
        }
        if (!free_bits) {
            slot = length++;
            packed[slot] = 0;
            free_bits = 8;
        }
        --free_bits;
    }
    memcpy(out, "RNC\2", 4);
    put_be32(out + 4, (uint32_t)size);
    put_be32(out + 8, (uint32_t)length);
    put_be16(out + 12, inst_rnc_crc16(in, size));
    put_be16(out + 14, inst_rnc_crc16(packed, length));
    out[16] = out[17] = 0;
    return 18 + length;
}
#endif
