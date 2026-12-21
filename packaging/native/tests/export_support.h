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
static int capture_write(const char *path, const uint8_t *bytes, size_t size)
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
    strcpy(f->path, path);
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
static const CapturedFile *capture_find(const char *suffix)
{
    const size_t n = strlen(suffix);
    for (size_t i = 0; i < captured_count; ++i) {
        const size_t length = strlen(captured[i].path);
        if (length >= n && !strcmp(captured[i].path + length - n, suffix)) return &captured[i];
    }
    return nullptr;
}

/** Forgets every captured file. */
static void capture_reset(void)
{
    for (size_t i = 0; i < captured_count; ++i) free(captured[i].bytes);
    captured_count = 0;
}

/**
 * Stores a big endian word.
 * @param p Four writable bytes.
 * @param v The word.
 */
static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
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
static size_t pack_build(uint8_t *out, const uint8_t *const *sections, const size_t *sizes, size_t count)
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
static size_t rnc_store(uint8_t *out, const uint8_t *data, size_t size)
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
    out[12] = (uint8_t)(crc_out >> 8);
    out[13] = (uint8_t)crc_out;
    out[14] = (uint8_t)(crc_in >> 8);
    out[15] = (uint8_t)crc_in;
    out[16] = out[17] = 0;
    return 18 + packed;
}
#endif
