/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test fixture of the pack readers: a throwaway user tree under the working directory, a PNG encoder with
 * stored deflate blocks and a GLB builder. Each test includes it once and names its units as assets/....
 */
#ifndef PACK_FIXTURE_H
#define PACK_FIXTURE_H

#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "motech/pack.h"

static int failures;
#define CHECK(x)                                                                     \
    do {                                                                             \
        if (!(x)) {                                                                  \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);            \
            failures++;                                                              \
        }                                                                            \
    } while (0)

/**
 * Creates a fresh user tree with an empty base layer below the working directory.
 * @param root Receives the tree path.
 * @param capacity Size of root.
 */
[[maybe_unused]] static void fx_tree(char *root, size_t capacity)
{
    if (snprintf(root, capacity, "pack_fixture_XXXXXX") < 0) exit(2);
    if (!mkdtemp(root)) {
        perror("mkdtemp");
        exit(2);
    }
    char base[256];
    if (snprintf(base, sizeof base, "%s/base", root) < 0) exit(2);
    mkdir(base, 0700);
}

/**
 * Removes one entry of the tree walk.
 * @param path The entry.
 * @return 0 to go on.
 */
[[maybe_unused]] static int fx_remove_entry(const char *path, const struct stat *info, int flag, struct FTW *walk)
{
    (void)info;
    (void)flag;
    (void)walk;
    return remove(path);
}

/**
 * Deletes a user tree and everything below it.
 * @param root The tree path.
 */
[[maybe_unused]] static void fx_drop(const char *root)
{
    nftw(root, fx_remove_entry, 8, FTW_DEPTH | FTW_PHYS);
}

/**
 * Writes one file of a layer, creating every directory above it.
 * @param root The tree path.
 * @param layer The layer directory, base or mods/<name>.
 * @param path The pack path of the file.
 * @param data The bytes.
 * @param size Their count.
 */
[[maybe_unused]] static void fx_write(const char *root, const char *layer, const char *path, const void *data,
                                      size_t size)
{
    char full[512], joined[256];
    if (snprintf(full, sizeof full, "%s", root) < 0) exit(2);
    if (snprintf(joined, sizeof joined, "%s/%s", layer, path) < 0) exit(2);
    const char *cut = joined;
    for (const char *slash; (slash = strchr(cut, '/')); cut = slash + 1) {
        size_t used = strlen(full);
        if (snprintf(full + used, sizeof full - used, "/%.*s", (int)(slash - cut), cut) < 0) exit(2);
        mkdir(full, 0700);
    }
    size_t used = strlen(full);
    if (snprintf(full + used, sizeof full - used, "/%s", cut) < 0) exit(2);
    FILE *file = fopen(full, "wb");
    if (!file || fwrite(data, 1, size, file) != size || fclose(file) != 0) {
        perror(full);
        exit(2);
    }
}

/**
 * Mounts a user tree, with one mod on top when mod is given.
 * @param root The tree path.
 * @param mod The mod folder name, nullptr for none.
 * @return The VFS, the caller destroys it.
 */
[[maybe_unused]] static MoTechVfs *fx_mount(const char *root, const char *mod)
{
    MoTechVfs *vfs = motech_vfs_create();
    const char *mods[1] = {mod};
    if (!vfs || motech_vfs_mount(vfs, root, mod ? mods : nullptr, mod ? 1 : 0) != 0) {
        (void)fprintf(stderr, "mount failed\n");
        exit(2);
    }
    return vfs;
}

/**
 * Appends a big endian 32 bit value.
 * @param out The buffer.
 * @param at The write position, advanced.
 * @param value The value.
 */
[[maybe_unused]] static void fx_be32(uint8_t *out, size_t *at, uint32_t value)
{
    for (unsigned end = 32u; end > 0u; end -= 8u) out[(*at)++] = (uint8_t)(value >> (end - 8u));
}

/**
 * Computes the CRC-32 of a PNG chunk.
 * @param data The bytes.
 * @param size Their count.
 * @return The checksum.
 */
[[maybe_unused]] static uint32_t fx_crc(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit) crc = crc >> 1u ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/**
 * Appends one PNG chunk.
 * @param out The file buffer.
 * @param at The write position, advanced.
 * @param type The four letter chunk type.
 * @param body The chunk bytes.
 * @param size Their count.
 */
[[maybe_unused]] static void fx_chunk(uint8_t *out, size_t *at, const char *type, const uint8_t *body, size_t size)
{
    fx_be32(out, at, (uint32_t)size);
    const size_t start = *at;
    memcpy(out + *at, type, 4);
    *at += 4;
    if (size) memcpy(out + *at, body, size);
    *at += size;
    fx_be32(out, at, fx_crc(out + start, size + 4));
}

/** The header fields of a PNG that fx_png writes. */
typedef struct {
    uint32_t width, height;
    int depth;     /* bits of a sample */
    int ctype;     /* the PNG color type */
    int interlace; /* the interlace method byte */
} FxImage;

/**
 * Encodes a PNG whose pixel data is one stored deflate block.
 * @param out The file buffer, large enough for the scanlines plus 200 bytes.
 * @param image The header fields.
 * @param extra A PLTE or tRNS chunk set already encoded, nullptr for none.
 * @param extra_size The size of extra.
 * @param scan The scanlines, each led by its filter byte.
 * @param scan_size Their count.
 * @return The file size.
 */
[[maybe_unused]] static size_t fx_png(uint8_t *out, const FxImage *image, const uint8_t *extra, size_t extra_size,
                                      const uint8_t *scan, size_t scan_size)
{
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    size_t at = 0;
    memcpy(out, signature, 8);
    at = 8;
    uint8_t header[13];
    size_t h = 0;
    fx_be32(header, &h, image->width);
    fx_be32(header, &h, image->height);
    header[8] = (uint8_t)image->depth;
    header[9] = (uint8_t)image->ctype;
    header[10] = 0;
    header[11] = 0;
    header[12] = (uint8_t)image->interlace;
    fx_chunk(out, &at, "IHDR", header, sizeof header);
    if (extra_size) {
        memcpy(out + at, extra, extra_size);
        at += extra_size;
    }
    uint8_t *zlib = malloc(scan_size + 16);
    if (!zlib) exit(2);
    size_t z = 0;
    zlib[z++] = 0x78;
    zlib[z++] = 0x01;
    zlib[z++] = 1;
    zlib[z++] = (uint8_t)scan_size;
    zlib[z++] = (uint8_t)(scan_size >> 8u);
    zlib[z++] = (uint8_t)~scan_size;
    zlib[z++] = (uint8_t)(~scan_size >> 8u);
    memcpy(zlib + z, scan, scan_size);
    z += scan_size;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < scan_size; ++i) {
        a = (a + scan[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    fx_be32(zlib, &z, b << 16u | a);
    fx_chunk(out, &at, "IDAT", zlib, z);
    free(zlib);
    fx_chunk(out, &at, "IEND", nullptr, 0);
    return at;
}

/**
 * Stores a little endian 32 bit value.
 * @param out The buffer.
 * @param at The write position, advanced.
 * @param value The value.
 */
[[maybe_unused]] static void fx_le32(uint8_t *out, size_t *at, uint32_t value)
{
    for (unsigned shift = 0u; shift < 32u; shift += 8u) out[(*at)++] = (uint8_t)(value >> shift);
}

/**
 * Builds a GLB file from a JSON text and a binary chunk, each padded to four bytes.
 * @param out The file buffer.
 * @param json The glTF JSON text.
 * @param bin The binary chunk, nullptr for none.
 * @param bin_size The size of bin, a multiple of four.
 * @return The file size.
 */
[[maybe_unused]] static size_t fx_glb(uint8_t *out, const char *json, const uint8_t *bin, size_t bin_size)
{
    const size_t json_size = strlen(json);
    const size_t json_padded = (json_size + 3) & ~(size_t)3;
    size_t at = 12;
    fx_le32(out, &at, (uint32_t)json_padded);
    fx_le32(out, &at, 0x4E4F534Au);
    /* The chunk holds no terminator: the text, then spaces up to the padded size. */
    for (size_t i = 0; i < json_padded; ++i) out[at + i] = i < json_size ? (uint8_t)json[i] : (uint8_t)' ';
    at += json_padded;
    if (bin) {
        fx_le32(out, &at, (uint32_t)bin_size);
        fx_le32(out, &at, 0x004E4942u);
        memcpy(out + at, bin, bin_size);
        at += bin_size;
    }
    size_t head = 0;
    fx_le32(out, &head, 0x46546C67u);
    fx_le32(out, &head, 2);
    fx_le32(out, &head, (uint32_t)at);
    return at;
}

#endif
