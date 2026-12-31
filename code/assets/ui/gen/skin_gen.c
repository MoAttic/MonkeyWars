/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file skin_gen.c
 * @brief Writes the menu skin PNGs the menu loads from images/ui.
 *
 * The game never draws a skin from code. This tool renders each skin of the shared theme once and writes it as a PNG
 * under the directory named on the command line, with the same pixels the importer writes.
 */
#include "skin_pixels.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The largest side a skin may have. It keeps every size below within size_t and a PNG chunk length. */
#define SKIN_GEN_MAX_SIDE 4096

static uint32_t g_crc_table[256];
/**
 * Builds the CRC-32 table used by PNG chunks.
 */
static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++)
            c = (c & 1u) ? 0xEDB88320u ^ (c >> 1u) : c >> 1u;
        g_crc_table[n] = c;
    }
}
/**
 * Extends a running CRC-32 over bytes.
 * @param crc the running value, 0xFFFFFFFF to start
 * @param data the bytes
 * @param size the byte count
 * @return the new running value
 */
static uint32_t crc_update(uint32_t crc, const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; i++)
        crc = g_crc_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8u);
    return crc;
}
/**
 * Stores a big endian 32 bit value.
 * @param out room for 4 bytes
 * @param v the value
 */
static void store_be32(uint8_t *out, uint32_t v)
{
    out[0] = (uint8_t)(v >> 24u);
    out[1] = (uint8_t)(v >> 16u);
    out[2] = (uint8_t)(v >> 8u);
    out[3] = (uint8_t)v;
}
/**
 * Writes one PNG chunk with its length and CRC.
 * @param f the open file
 * @param type the four letter chunk type
 * @param data the chunk body, or NULL when size is 0
 * @param size the body byte count
 * @return true when every byte was accepted
 */
static bool put_chunk(FILE *f, const char *type, const uint8_t *data, size_t size)
{
    uint8_t head[8];
    store_be32(head, (uint32_t)size);
    memcpy(head + 4, type, 4);
    uint32_t crc = crc_update(0xFFFFFFFFu, head + 4, 4);
    crc = crc_update(crc, data, size);
    uint8_t tail[4];
    store_be32(tail, crc ^ 0xFFFFFFFFu);
    if (fwrite(head, 1, sizeof head, f) != sizeof head)
        return false;
    if (size && fwrite(data, 1, size, f) != size)
        return false;
    return fwrite(tail, 1, sizeof tail, f) == sizeof tail;
}
/**
 * Wraps the filtered scanlines of an image in a zlib stream of stored deflate blocks.
 * @param raw the scanlines
 * @param raw_size their byte count, above 0
 * @param size receives the stream byte count
 * @return the stream, to be freed by the caller, or NULL without memory
 */
static uint8_t *zlib_stored(const uint8_t *raw, size_t raw_size, size_t *size)
{
    const size_t blocks = (raw_size + 65534u) / 65535u;
    uint8_t *z = malloc(2u + raw_size + blocks * 5u + 4u);
    if (!z)
        return NULL;
    size_t at = 0;
    z[at++] = 0x78;
    z[at++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw_size; i++) {
        a = (a + raw[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    for (size_t off = 0; off < raw_size;) {
        const size_t n = raw_size - off > 65535u ? 65535u : raw_size - off;
        z[at++] = off + n >= raw_size ? 1 : 0;
        z[at++] = (uint8_t)n;
        z[at++] = (uint8_t)(n >> 8u);
        z[at++] = (uint8_t)~n;
        z[at++] = (uint8_t)(~n >> 8u);
        memcpy(z + at, raw + off, n);
        at += n;
        off += n;
    }
    store_be32(z + at, (b << 16u) | a);
    *size = at + 4u;
    return z;
}
/**
 * Writes an RGBA8 image as a PNG.
 * @param path the file to write
 * @param w the width, 1 to SKIN_GEN_MAX_SIDE
 * @param h the height, 1 to SKIN_GEN_MAX_SIDE
 * @param rgba the texels, row 0 on top
 * @return 0 on success, -1 on a write or memory failure
 */
static int write_png(const char *path, int w, int h, const uint8_t *rgba)
{
    const size_t row = (size_t)w * 4u + 1u;
    const size_t raw_size = row * (size_t)h;
    uint8_t *raw = malloc(raw_size);
    if (!raw)
        return -1;
    for (int y = 0; y < h; y++) {
        raw[(size_t)y * row] = 0;
        memcpy(raw + (size_t)y * row + 1u, rgba + (size_t)y * (row - 1u), row - 1u);
    }
    size_t z_size = 0;
    uint8_t *z = zlib_stored(raw, raw_size, &z_size);
    free(raw);
    if (!z)
        return -1;
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(z);
        return -1;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    uint8_t ihdr[13] = {0, 0, 0, 0, 0, 0, 0, 0, 8, 6, 0, 0, 0};
    store_be32(ihdr, (uint32_t)w);
    store_be32(ihdr + 4, (uint32_t)h);
    const bool opened = fwrite(sig, 1, sizeof sig, f) == sizeof sig && put_chunk(f, "IHDR", ihdr, sizeof ihdr);
    bool ok = opened && put_chunk(f, "IDAT", z, z_size) && put_chunk(f, "IEND", NULL, 0);
    /* The last bytes reach the disk at the close, so its failure is a failed write too. */
    if (fclose(f) != 0)
        ok = false;
    free(z);
    return ok ? 0 : -1;
}
/** Tells whether a side of a skin is one the tool writes. */
static bool side_usable(int side)
{
    return side > 0 && side <= SKIN_GEN_MAX_SIDE;
}
/** Tells whether a skin names its file and has a size the tool writes. */
static bool spec_usable(const MwuiSkinSpec *spec)
{
    if (!spec || !spec->pack_path)
        return false;
    return side_usable(spec->width) && side_usable(spec->height);
}
/**
 * Renders one skin into the output directory.
 * @param theme the shared theme
 * @param skin the skin id
 * @param dir the output directory
 * @return true when the PNG was written
 */
static bool write_skin(const MwuiTheme *theme, MwuiSkin skin, const char *dir)
{
    const MwuiSkinSpec *spec = mwui_theme_skin(theme, skin);
    if (!spec_usable(spec)) {
        (void)fprintf(stderr, "skin_gen: skin %d has no usable spec\n", (int)skin);
        return false;
    }
    const char *slash = strrchr(spec->pack_path, '/');
    const char *name = slash ? slash + 1 : spec->pack_path;
    char path[4096];
    const int length = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (length < 0 || (size_t)length >= sizeof path) {
        (void)fprintf(stderr, "skin_gen: the path of %s is too long\n", name);
        return false;
    }
    const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
    uint8_t *rgba = malloc(bytes);
    if (!rgba || skin_pixels(theme, skin, rgba, bytes) != bytes) {
        (void)fprintf(stderr, "skin_gen: skin %d has no pixels\n", (int)skin);
        free(rgba);
        return false;
    }
    const bool written = write_png(path, spec->width, spec->height, rgba) == 0;
    free(rgba);
    if (!written)
        (void)fprintf(stderr, "skin_gen: cannot write %s\n", path);
    return written;
}
/**
 * Renders every skin of the shared theme into the directory named by argv[1].
 * @param argc the argument count
 * @param argv the arguments
 * @return 0 when every skin was written, 1 otherwise
 */
int main(int argc, char **argv)
{
    if (argc != 2) {
        (void)fprintf(stderr, "usage: skin_gen <output dir>\n");
        return 1;
    }
    crc_init();
    const MwuiTheme *theme = mwui_theme_shared();
    for (int skin = MWUI_SKIN_NONE + 1; skin < MWUI_SKIN_COUNT; skin++) {
        if (!write_skin(theme, (MwuiSkin)skin, argv[1]))
            return 1;
    }
    return 0;
}
