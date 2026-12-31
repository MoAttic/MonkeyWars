/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef EXPORT_SUPPORT_H
#define EXPORT_SUPPORT_H
/* Helpers of the export tests: an in memory file writer, a pack builder and a stored RNC2 encoder. */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_sprite.h"

enum { CAPTURE_MAX = 2048 };

/** One file the code under test wrote. */
typedef struct {
    char path[256];
    uint8_t *bytes;
    size_t size;
} CapturedFile;

static CapturedFile captured[CAPTURE_MAX];
static size_t captured_count;

/**
 * The InstWriteFile of the tests: keeps the file in memory and refuses a path written twice.
 * @param path The file path.
 * @param bytes The content.
 * @param size Its length.
 * @return 0 on success, -1 with errno EEXIST or ENOMEM.
 */
[[maybe_unused]] static int capture_write(const char *path, const uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i < captured_count; ++i)
        if (!strcmp(captured[i].path, path)) {
            errno = EEXIST;
            return -1;
        }
    if (captured_count == CAPTURE_MAX || strlen(path) >= sizeof captured[0].path) {
        errno = ENOMEM;
        return -1;
    }
    CapturedFile *f = &captured[captured_count++];
    memcpy(f->path, path, strlen(path) + 1);
    f->bytes = malloc(size ? size : 1);
    if (!f->bytes) return -1;
    memcpy(f->bytes, bytes, size);
    f->size = size;
    return 0;
}

/**
 * Finds a captured file whose path ends with a suffix.
 * @param suffix The path ending.
 * @return The file, nullptr when none matches.
 */
[[maybe_unused]] static const CapturedFile *capture_find(const char *suffix)
{
    const size_t n = strlen(suffix);
    for (size_t i = 0; i < captured_count; ++i) {
        const size_t length = strlen(captured[i].path);
        if (length >= n && !strcmp(captured[i].path + length - n, suffix)) return &captured[i];
    }
    return nullptr;
}

/** Forgets every captured file. */
[[maybe_unused]] static void capture_reset(void)
{
    for (size_t i = 0; i < captured_count; ++i) free(captured[i].bytes);
    captured_count = 0;
}

/**
 * Stores a big endian word.
 * @param p Four writable bytes.
 * @param v The word.
 */
[[maybe_unused]] static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)(v >> 16U);
    p[2] = (uint8_t)(v >> 8U);
    p[3] = (uint8_t)v;
}

/**
 * Builds a pack of {count, count + 1 offsets, sections}.
 * @param out Receives the pack.
 * @param sections The sections.
 * @param sizes Their lengths.
 * @param count Their count.
 * @return The pack's length.
 */
[[maybe_unused]] static size_t pack_build(uint8_t *out, const uint8_t *const *sections, const size_t *sizes, size_t count)
{
    size_t at = 4 * (count + 2);
    put_be32(out, (uint32_t)count);
    for (size_t i = 0; i < count; ++i) {
        put_be32(out + 4 + 4 * i, (uint32_t)at);
        memcpy(out + at, sections[i], sizes[i]);
        at += sizes[i];
    }
    put_be32(out + 4 + 4 * count, (uint32_t)at);
    return at;
}

/**
 * Encodes bytes as an RNC method 2 stream that stores every byte as a literal.
 * @param out Receives the stream, at least 20 + 9 * size / 8 + size bytes.
 * @param data The bytes.
 * @param size Their length.
 * @return The stream's length.
 */
[[maybe_unused]] static size_t rnc_store(uint8_t *out, const uint8_t *data, size_t size)
{
    uint8_t *p = out + 18, *container = nullptr;
    int left = 0;
    for (size_t i = 0; i < size + 2; ++i) { /* two flag bits first, then one clear bit and one byte for each byte */
        if (!left) {
            container = p++;
            *container = 0;
            left = 8;
        }
        --left;
        if (i >= 2) *p++ = data[i - 2];
    }
    const size_t packed = (size_t)(p - (out + 18));
    memcpy(out, "RNC\2", 4);
    put_be32(out + 4, (uint32_t)size);
    put_be32(out + 8, (uint32_t)packed);
    const uint16_t crc_out = inst_rnc_crc16(data, size), crc_in = inst_rnc_crc16(out + 18, packed);
    out[12] = (uint8_t)((unsigned)crc_out >> 8U);
    out[13] = (uint8_t)crc_out;
    out[14] = (uint8_t)((unsigned)crc_in >> 8U);
    out[15] = (uint8_t)crc_in;
    out[16] = out[17] = 0;
    return 18 + packed;
}

/**
 * Reads a big endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
[[maybe_unused]] static uint32_t read_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24U | (uint32_t)p[1] << 16U | (uint32_t)p[2] << 8U | (uint32_t)p[3];
}

/**
 * Reads a little endian word.
 * @param p Four readable bytes.
 * @return The word.
 */
[[maybe_unused]] static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8U | (uint32_t)p[2] << 16U | (uint32_t)p[3] << 24U;
}

/**
 * Fills bytes with a pattern in which no two neighbours are equal and no byte is 0 or 0xFF.
 * @param p The bytes.
 * @param size Their length.
 * @param seed Where the pattern starts.
 */
[[maybe_unused]] static void fill_pattern(uint8_t *p, size_t size, unsigned seed)
{
    for (size_t i = 0; i < size; ++i) p[i] = (uint8_t)(1 + (seed + 7 * i) % 250);
}

/**
 * The byte of plane k at record j in a plane leaf of plane_leaf_build.
 * @param k The plane.
 * @param j The record.
 * @return The byte.
 */
[[maybe_unused]] static uint8_t plane_byte(size_t k, size_t j)
{
    return (uint8_t)(3 * k + j + 1);
}

/**
 * Builds an empty directory: n 0 and an end of 8.
 * @param out Receives 8 bytes.
 * @return 8.
 */
[[maybe_unused]] static size_t dir_empty(uint8_t *out)
{
    put_be32(out, 0);
    put_be32(out + 4, 8);
    return 8;
}

/**
 * Builds a leaf of u32 stride, u32 count and count patterned records.
 * @param out Receives the leaf.
 * @param stride The record size.
 * @param count The record count.
 * @param seed The pattern seed.
 * @return The leaf's length.
 */
[[maybe_unused]] static size_t leaf_build(uint8_t *out, size_t stride, size_t count, unsigned seed)
{
    put_be32(out, (uint32_t)stride);
    put_be32(out + 4, (uint32_t)count);
    fill_pattern(out + 8, stride * count, seed);
    return 8 + stride * count;
}

/**
 * Builds a plane leaf of u32 stride, u32 count and stride planes of count bytes, plane k record j holding
 * plane_byte(k, j).
 * @param out Receives the leaf.
 * @param stride The record size.
 * @param count The record count.
 * @return The leaf's length.
 */
[[maybe_unused]] static size_t planes_build(uint8_t *out, size_t stride, size_t count)
{
    put_be32(out, (uint32_t)stride);
    put_be32(out + 4, (uint32_t)count);
    for (size_t k = 0; k < stride; ++k)
        for (size_t j = 0; j < count; ++j) out[8 + k * count + j] = plane_byte(k, j);
    return 8 + stride * count;
}
#endif
