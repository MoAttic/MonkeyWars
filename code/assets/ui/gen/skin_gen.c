/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file skin_gen.c
 * @brief Writes the menu skin PNGs the runtime loads from images/ui.
 *
 * The game never draws a skin from code. This tool renders each skin of the shared theme once and writes it as a PNG
 * under the directory named on the command line. The files are committed beside this tool and the importer ships them.
 */
#include "skin_pixels.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t g_crc_table[256];
/**
 * Builds the CRC-32 table used by PNG chunks.
 */
static void crc_init(void)
{
    for (uint32_t n = 0; n < 256; n++) {
        uint32_t c = n;
        for (int k = 0; k < 8; k++)
            c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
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
        crc = g_crc_table[(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
    return crc;
}
/**
 * Writes a big endian 32 bit value.
 * @param f the f
 * @param v the v
 */
static void put_be32(FILE *f, uint32_t v)
{
    const uint8_t b[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    fwrite(b, 1, 4, f);
}
/**
 * Writes one PNG chunk with its length and CRC.
 * @param f the f
 * @param type the type
 * @param data the data
 * @param size the size
 */
static void put_chunk(FILE *f, const char type[4], const uint8_t *data, size_t size)
{
    put_be32(f, (uint32_t)size);
    fwrite(type, 1, 4, f);
    if (size)
        fwrite(data, 1, size, f);
    uint32_t crc = crc_update(0xFFFFFFFFu, (const uint8_t *)type, 4);
    crc = crc_update(crc, data, size);
    put_be32(f, crc ^ 0xFFFFFFFFu);
}
/**
 * Writes an RGBA8 image as a PNG with stored deflate blocks.
 * @return 0 on success, -1 on a write or memory failure
 * @param path the path
 * @param w the w
 * @param h the h
 * @param rgba the rgba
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
        memcpy(raw + (size_t)y * row + 1u, rgba + (size_t)y * (size_t)w * 4u, (size_t)w * 4u);
    }
    const size_t blocks = (raw_size + 65534u) / 65535u;
    const size_t z_size = 2u + raw_size + blocks * 5u + 4u;
    uint8_t *z = malloc(z_size);
    if (!z) {
        free(raw);
        return -1;
    }
    size_t at = 0;
    z[at++] = 0x78;
    z[at++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw_size; i++) {
        a = (a + raw[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    for (size_t off = 0; off < raw_size || (raw_size == 0 && off == 0);) {
        const size_t n = raw_size - off > 65535u ? 65535u : raw_size - off;
        z[at++] = off + n >= raw_size ? 1 : 0;
        z[at++] = (uint8_t)n;
        z[at++] = (uint8_t)(n >> 8);
        z[at++] = (uint8_t)~n;
        z[at++] = (uint8_t)(~n >> 8);
        memcpy(z + at, raw + off, n);
        at += n;
        off += n;
        if (raw_size == 0)
            break;
    }
    const uint32_t adler = (b << 16) | a;
    z[at++] = (uint8_t)(adler >> 24);
    z[at++] = (uint8_t)(adler >> 16);
    z[at++] = (uint8_t)(adler >> 8);
    z[at++] = (uint8_t)adler;
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(raw);
        free(z);
        return -1;
    }
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    fwrite(sig, 1, 8, f);
    uint8_t ihdr[13] = {(uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                        (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
                        8, 6, 0, 0, 0};
    put_chunk(f, "IHDR", ihdr, sizeof ihdr);
    put_chunk(f, "IDAT", z, at);
    put_chunk(f, "IEND", NULL, 0);
    const int bad = ferror(f);
    fclose(f);
    free(raw);
    free(z);
    return bad ? -1 : 0;
}
/**
 * Renders every skin of the shared theme into the directory named by argv[1].
 * @return 0 when every skin was written, 1 otherwise
 * @param argc the argc
 * @param argv the argv
 */
int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: skin_gen <output dir>\n");
        return 1;
    }
    crc_init();
    const MwuiTheme *theme = mwui_theme_shared();
    for (int skin = MWUI_SKIN_NONE + 1; skin < MWUI_SKIN_COUNT; skin++) {
        const MwuiSkinSpec *spec = mwui_theme_skin(theme, (MwuiSkin)skin);
        const size_t bytes = (size_t)spec->width * (size_t)spec->height * 4u;
        uint8_t *rgba = malloc(bytes);
        if (!rgba || skin_pixels(theme, (MwuiSkin)skin, rgba, bytes) != bytes) {
            fprintf(stderr, "skin_gen: skin %d has no pixels\n", skin);
            return 1;
        }
        char path[512];
        const char *name = strrchr(spec->pack_path, '/');
        snprintf(path, sizeof path, "%s/%s", argv[1], name ? name + 1 : spec->pack_path);
        if (write_png(path, spec->width, spec->height, rgba) != 0) {
            fprintf(stderr, "skin_gen: cannot write %s\n", path);
            return 1;
        }
        free(rgba);
    }
    return 0;
}
