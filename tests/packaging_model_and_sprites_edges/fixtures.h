/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PACKAGING_EDGE_FIXTURES_H
#define PACKAGING_EDGE_FIXTURES_H
/* Synthetic cartridge bytes: big endian packs, a literal only RNC2 writer and exact size copies, so
 * the address sanitizer sees a read past the end of any damaged buffer. */
#include "packaging/native/inst_sprite.h"
#include "test_check.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size, capacity;
} Bytes;

static inline void bytes_add(Bytes *b, const void *data, size_t size) {
    if (!size)
        return;
    if (!b->data || b->size + size > b->capacity) {
        size_t capacity = b->capacity ? b->capacity : 64;
        while (capacity < b->size + size)
            capacity *= 2;
        uint8_t *grown = realloc(b->data, capacity);
        if (!grown)
            abort();
        b->data = grown;
        b->capacity = capacity;
    }
    if (!b->data)
        abort();
    if (data)
        memcpy(b->data + b->size, data, size);
    else
        memset(b->data + b->size, 0, size);
    b->size += size;
}

static inline void add8(Bytes *b, unsigned v) {
    const uint8_t byte = (uint8_t)v;
    bytes_add(b, &byte, 1);
}

static inline void add16(Bytes *b, unsigned v) {
    add8(b, v >> 8u);
    add8(b, v);
}

static inline void add32(Bytes *b, uint32_t v) {
    add16(b, v >> 16u);
    add16(b, v);
}

static inline void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

/* {count, count + 1 offsets, sections}. */
static inline Bytes pack_of(const Bytes *sections, size_t count) {
    Bytes out = {0};
    add32(&out, (uint32_t)count);
    size_t at = 4 * (count + 2);
    for (size_t i = 0; i < count; ++i) {
        add32(&out, (uint32_t)at);
        at += sections[i].size;
    }
    add32(&out, (uint32_t)at);
    for (size_t i = 0; i < count; ++i)
        bytes_add(&out, sections[i].data, sections[i].size);
    return out;
}

/* pack_of that frees the sections it took. */
static inline Bytes pack_take(Bytes *sections, size_t count) {
    Bytes out = pack_of(sections, count);
    for (size_t i = 0; i < count; ++i) {
        free(sections[i].data);
        sections[i] = (Bytes){0};
    }
    return out;
}

static inline void rnc_header(Bytes *out, unsigned version, uint32_t unpacked,
                              uint16_t unpacked_crc, const uint8_t *packed, size_t packed_size) {
    bytes_add(out, "RNC", 3);
    add8(out, version);
    add32(out, unpacked);
    add32(out, (uint32_t)packed_size);
    add16(out, unpacked_crc);
    add16(out, inst_rnc_crc16(packed, packed_size));
    add16(out, 0);
    bytes_add(out, packed, packed_size);
}

/* An RNC2 stream of literals only: a 0 bit before each byte, after the two bits the reader skips.
 */
static inline Bytes rnc2_of(const uint8_t *data, size_t size) {
    Bytes body = {0};
    add8(&body, 0); /* every bit is 0, so each control byte is */
    for (size_t i = 0, bits = 2; i < size; ++i, ++bits) {
        if (bits % 8 == 0)
            add8(&body, 0);
        add8(&body, data[i]);
    }
    Bytes out = {0};
    rnc_header(&out, 2, (uint32_t)size, inst_rnc_crc16(data, size), body.data, body.size);
    free(body.data);
    return out;
}

static inline uint8_t *exact_copy(const void *bytes, size_t size) {
    uint8_t *out = malloc(size ? size : 1);
    Test_Check(out != NULL, "memory for a copy");
    if (size)
        memcpy(out, bytes, size);
    return out;
}

static inline uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    return *state = x;
}

/* A world root table: group 0 objects, group 3 textures, group 16 sprites, the others empty. */
enum { FIXTURE_GROUPS = 17 };

static inline Bytes world_of(const Bytes *objects, const Bytes *textures, const Bytes *sprites) {
    Bytes groups[FIXTURE_GROUPS] = {0};
    if (objects)
        groups[0] = *objects;
    if (textures)
        groups[3] = *textures;
    if (sprites)
        groups[16] = *sprites;
    return pack_of(groups, FIXTURE_GROUPS);
}
#endif
