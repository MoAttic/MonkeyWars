/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_png.c
 * @brief The one PNG decoder: zlib inflate, scanline unfiltering and conversion to RGBA8.
 */
#include "assets/pack_png.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

typedef struct Bits {
    const uint8_t *data;
    size_t size;
    size_t at;
    uint32_t hold;
    unsigned count;
} Bits;

typedef struct Huffman {
    uint16_t count[16];
    uint16_t symbol[288];
} Huffman;

typedef struct Out {
    uint8_t *data;
    size_t size;
    size_t cap;
    size_t limit; /* the exact size the image needs: a stream that yields more is corrupt */
} Out;
/**
 * Reads bits from the stream, least significant first.
 * @return the value, or -1 when the stream ends
 * @param b the b
 * @param need the need
 */
static int bits_take(Bits *b, unsigned need)
{
    while (b->count < need) {
        if (b->at >= b->size)
            return -1;
        b->hold |= (uint32_t)b->data[b->at++] << b->count;
        b->count += 8u;
    }
    const int v = (int)(b->hold & ((1u << need) - 1u));
    b->hold >>= need;
    b->count -= need;
    return v;
}
/**
 * Builds a canonical Huffman table from code lengths.
 * @return 0 on success, -1 for an over subscribed set
 * @param h the h
 * @param length the length
 * @param n the n
 */
static int huff_build(Huffman *h, const uint8_t *length, int n)
{
    uint16_t offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++)
        h->count[length[i]]++;
    int left = 1;
    for (int len = 1; len < 16; len++) {
        left = left * 2 - h->count[len];
        if (left < 0)
            return -1;
    }
    offs[1] = 0;
    for (int len = 1; len < 15; len++)
        offs[len + 1] = (uint16_t)(offs[len] + h->count[len]);
    for (int i = 0; i < n; i++)
        if (length[i])
            h->symbol[offs[length[i]]++] = (uint16_t)i;
    return 0;
}
/**
 * Decodes one symbol.
 * @return the symbol, or -1 for a bad code or a short stream
 * @param b the b
 * @param h the h
 */
static int huff_decode(Bits *b, const Huffman *h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        const int bit = bits_take(b, 1);
        if (bit < 0)
            return -1;
        code += bit; /* the low bit of code is clear here */
        const int count = h->count[len];
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first = (first + count) * 2;
        code *= 2;
    }
    return -1;
}
/**
 * Appends one byte to the output, growing it up to its limit.
 * @return 0 on success, -1 past the limit, -2 on memory failure
 * @param o the o
 * @param v the v
 */
static int out_put(Out *o, uint8_t v)
{
    if (o->size == o->cap) {
        if (o->cap >= o->limit)
            return -1;
        size_t cap = o->cap ? o->cap * 2u : 4096u;
        if (cap > o->limit)
            cap = o->limit;
        uint8_t *grown = realloc(o->data, cap);
        if (!grown)
            return -2;
        o->data = grown;
        o->cap = cap;
    }
    o->data[o->size++] = v;
    return 0;
}

static const uint16_t k_len_base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint16_t k_len_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t k_dist_base[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                         193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint16_t k_dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
/**
 * Inflates one block of literals and matches.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the b
 * @param o the o
 * @param lit the lit
 * @param dist the dist
 */
static int inflate_codes(Bits *b, Out *o, const Huffman *lit, const Huffman *dist)
{
    for (;;) {
        int sym = huff_decode(b, lit);
        if (sym < 0)
            return -1;
        if (sym < 256) {
            const int put = out_put(o, (uint8_t)sym);
            if (put)
                return put;
        } else if (sym == 256) {
            return 0;
        } else {
            sym -= 257;
            if (sym >= 29)
                return -1;
            const int extra = bits_take(b, (unsigned)k_len_extra[sym]);
            if (extra < 0)
                return -1;
            const int len = k_len_base[sym] + extra;
            const int ds = huff_decode(b, dist);
            if (ds < 0 || ds >= 30)
                return -1;
            const int dextra = bits_take(b, (unsigned)k_dist_extra[ds]);
            if (dextra < 0)
                return -1;
            const size_t back = (size_t)k_dist_base[ds] + (size_t)dextra;
            if (back > o->size)
                return -1;
            for (int i = 0; i < len; i++) {
                const int put = out_put(o, o->data[o->size - back]);
                if (put)
                    return put;
            }
        }
    }
}
/**
 * Inflates a zlib stream.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param data the data
 * @param size the size
 * @param o the o
 */
static int zlib_inflate(const uint8_t *data, size_t size, Out *o)
{
    if (size < 6 || ((unsigned)data[0] & 0x0Fu) != 8u || (((unsigned)data[0] << 8u) | (unsigned)data[1]) % 31u != 0 ||
        ((unsigned)data[1] & 0x20u))
        return -1;
    Bits b = {data + 2, size - 2, 0, 0, 0};
    int last;
    do {
        last = bits_take(&b, 1);
        const int type = bits_take(&b, 2);
        if (last < 0 || type < 0)
            return -1;
        if (type == 0) {
            b.hold = 0;
            b.count = 0;
            if (b.at + 4 > b.size)
                return -1;
            const unsigned len = (unsigned)b.data[b.at] | (unsigned)b.data[b.at + 1] << 8u;
            const unsigned nlen = (unsigned)b.data[b.at + 2] | (unsigned)b.data[b.at + 3] << 8u;
            b.at += 4;
            if ((len ^ 0xFFFFu) != nlen || b.at + len > b.size)
                return -1;
            for (unsigned i = 0; i < len; i++) {
                const int put = out_put(o, b.data[b.at++]);
                if (put)
                    return put;
            }
        } else if (type == 1) {
            uint8_t length[288 + 30];
            for (int i = 0; i < 144; i++)
                length[i] = 8;
            for (int i = 144; i < 256; i++)
                length[i] = 9;
            for (int i = 256; i < 280; i++)
                length[i] = 7;
            for (int i = 280; i < 288; i++)
                length[i] = 8;
            Huffman lit, dist;
            huff_build(&lit, length, 288);
            for (int i = 0; i < 30; i++)
                length[i] = 5;
            huff_build(&dist, length, 30);
            const int r = inflate_codes(&b, o, &lit, &dist);
            if (r)
                return r;
        } else if (type == 2) {
            static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            const int nlen = bits_take(&b, 5), ndist = bits_take(&b, 5), ncode = bits_take(&b, 4);
            if (nlen < 0 || ndist < 0 || ncode < 0)
                return -1;
            const int nl = nlen + 257, nd = ndist + 1;
            if (nl > 286 || nd > 30)
                return -1;
            uint8_t length[320];
            memset(length, 0, sizeof length);
            for (int i = 0; i < ncode + 4; i++) {
                const int v = bits_take(&b, 3);
                if (v < 0)
                    return -1;
                length[order[i]] = (uint8_t)v;
            }
            Huffman code;
            if (huff_build(&code, length, 19))
                return -1;
            uint8_t lens[320];
            memset(lens, 0, sizeof lens);
            int index = 0;
            while (index < nl + nd) {
                int sym = huff_decode(&b, &code);
                if (sym < 0)
                    return -1;
                if (sym < 16) {
                    lens[index++] = (uint8_t)sym;
                } else {
                    int prev = 0, rep;
                    if (sym == 16) {
                        if (index == 0)
                            return -1;
                        prev = lens[index - 1];
                        rep = bits_take(&b, 2);
                        rep = rep < 0 ? rep : rep + 3;
                    } else if (sym == 17) {
                        rep = bits_take(&b, 3);
                        rep = rep < 0 ? rep : rep + 3;
                    } else {
                        rep = bits_take(&b, 7);
                        rep = rep < 0 ? rep : rep + 11;
                    }
                    if (rep < 0 || index + rep > nl + nd)
                        return -1;
                    while (rep--)
                        lens[index++] = (uint8_t)prev;
                }
            }
            Huffman lit, dist;
            if (huff_build(&lit, lens, nl) || huff_build(&dist, lens + nl, nd))
                return -1;
            const int r = inflate_codes(&b, o, &lit, &dist);
            if (r)
                return r;
        } else {
            return -1;
        }
    } while (!last);
    return 0;
}
/**
 * Reads a big endian 32 bit value.
 * @param p the p
 * @return the value
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24u | (uint32_t)p[1] << 16u | (uint32_t)p[2] << 8u | (uint32_t)p[3];
}
/**
 * The Paeth predictor of the PNG filter.
 * @param a the a
 * @param b the b
 * @param c the c
 * @return the value
 */
static int paeth(int a, int b, int c)
{
    const int p = a + b - c;
    const int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc)
        return a;
    return pb <= pc ? b : c;
}
/**
 * Reads 8 bit gray, gray alpha, RGB, RGBA and palette images and 4 bit gray and palette images that are not interlaced,
 * and writes RGBA8.
 * @param data the PNG file bytes
 * @param size the PNG file length
 * @param out receives the decoded image, empty on failure
 * @return MOTECH_OK or a negative MoTechStatus
 */
int Pack_PngDecode(const void *data, size_t size, Pack_Image *out)
{
    if (!out)
        return MOTECH_ERR_INVALID;
    *out = (Pack_Image){0};
    if (!data)
        return MOTECH_ERR_INVALID;
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    const uint8_t *p = data;
    if (size < 8 + 12 || memcmp(p, sig, 8) != 0)
        return MOTECH_ERR_FORMAT;
    uint32_t w = 0, h = 0;
    int depth = 0, ctype = -1, interlace = 0;
    uint8_t palette[256 * 4];
    memset(palette, 0, sizeof palette);
    uint8_t *idat = NULL;
    size_t idat_size = 0;
    int status = MOTECH_OK;
    bool seen_header = false;
    bool seen_palette = false;
    size_t at = 8;
    while (at + 12 <= size) {
        const uint32_t len = be32(p + at);
        const uint8_t *type = p + at + 4;
        if (len > size - at - 12) {
            status = MOTECH_ERR_FORMAT;
            break;
        }
        const uint8_t *body = p + at + 8;
        if (memcmp(type, "IHDR", 4) == 0 && len == 13) {
            w = be32(body);
            h = be32(body + 4);
            depth = body[8];
            ctype = body[9];
            interlace = body[12];
            if (body[10] != 0 || body[11] != 0) { /* PNG defines one compression and one filter method */
                status = MOTECH_ERR_FORMAT;
                break;
            }
            seen_header = true;
        } else if (memcmp(type, "PLTE", 4) == 0 && len % 3 == 0 && len <= 768) {
            seen_palette = true;
            for (size_t i = 0; i < len / 3; i++) {
                palette[i * 4] = body[i * 3];
                palette[i * 4 + 1] = body[i * 3 + 1];
                palette[i * 4 + 2] = body[i * 3 + 2];
                palette[i * 4 + 3] = 255;
            }
        } else if (memcmp(type, "tRNS", 4) == 0 && ctype == 3) {
            for (uint32_t i = 0; i < len && i < 256; i++)
                palette[i * 4 + 3] = body[i];
        } else if (memcmp(type, "IDAT", 4) == 0 && len > 0) { /* realloc to size 0 is undefined */
            uint8_t *grown = realloc(idat, idat_size + len);
            if (!grown) {
                status = MOTECH_ERR_NOMEM;
                break;
            }
            idat = grown;
            memcpy(idat + idat_size, body, len);
            idat_size += len;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        at += 12 + (size_t)len;
    }
    if (status == MOTECH_OK && (!seen_header || w == 0 || h == 0 || w > 16384u || h > 16384u || !idat))
        status = MOTECH_ERR_FORMAT;
    const bool packed = depth == 4 && (ctype == 0 || ctype == 3); /* two samples a byte, the left one in the high bits */
    if (status == MOTECH_OK && (interlace != 0 || (depth != 8 && !packed)))
        status = MOTECH_ERR_UNSUPPORTED;
    int channels = 0;
    if (status == MOTECH_OK) {
        switch (ctype) {
        case 0:
        case 3:
            channels = 1;
            break;
        case 2:
            channels = 3;
            break;
        case 4:
            channels = 2;
            break;
        case 6:
            channels = 4;
            break;
        default:
            channels = 0;
            break;
        }
        if (!channels || (ctype == 3 && !seen_palette))
            status = MOTECH_ERR_FORMAT;
    }
    const size_t stride = packed ? ((size_t)w + 1u) / 2u : (size_t)w * (size_t)channels;
    Out raw = {0};
    if (status == MOTECH_OK) {
        raw.limit = (stride + 1u) * (size_t)h;
        const int r = zlib_inflate(idat, idat_size, &raw);
        if (r == 0)
            status = MOTECH_OK;
        else
            status = r == -2 ? MOTECH_ERR_NOMEM : MOTECH_ERR_FORMAT;
    }
    free(idat);
    if (status == MOTECH_OK && raw.size != raw.limit)
        status = MOTECH_ERR_FORMAT;
    uint8_t *rgba = NULL;
    if (status == MOTECH_OK) {
        rgba = malloc((size_t)w * (size_t)h * 4u);
        if (!rgba)
            status = MOTECH_ERR_NOMEM;
    }
    if (status == MOTECH_OK) {
        uint8_t *cur = raw.data;
        const uint8_t *prev = NULL;
        for (uint32_t y = 0; y < h && status == MOTECH_OK; y++) {
            const int filter = cur[0];
            uint8_t *row = cur + 1;
            for (size_t i = 0; i < stride; i++) {
                const int a = i >= (size_t)channels ? row[i - (size_t)channels] : 0;
                const int b = prev ? prev[i] : 0;
                const int c = prev && i >= (size_t)channels ? prev[i - (size_t)channels] : 0;
                int v = row[i];
                switch (filter) {
                case 0: break;
                case 1: v += a; break;
                case 2: v += b; break;
                case 3: v += (a + b) / 2; break;
                case 4: v += paeth(a, b, c); break;
                default: status = MOTECH_ERR_FORMAT; break;
                }
                if (status != MOTECH_OK)
                    break;
                row[i] = (uint8_t)v;
            }
            uint8_t *dst = rgba + (size_t)y * (size_t)w * 4u;
            for (uint32_t x = 0; status == MOTECH_OK && x < w; x++) {
                uint8_t nibble = 0;
                if (packed)
                    nibble = (uint8_t)(x & 1u ? row[x / 2u] % 16u : row[x / 2u] / 16u);
                const uint8_t sample = ctype == 0 ? (uint8_t)(nibble * 17u) : nibble; /* gray 15 is full white */
                const uint8_t *s = packed ? &sample : row + (size_t)x * (size_t)channels;
                uint8_t *px = dst + (size_t)x * 4u;
                if (ctype == 6) {
                    memcpy(px, s, 4);
                } else if (ctype == 2) {
                    px[0] = s[0], px[1] = s[1], px[2] = s[2], px[3] = 255;
                } else if (ctype == 0) {
                    px[0] = px[1] = px[2] = s[0], px[3] = 255;
                } else if (ctype == 4) {
                    px[0] = px[1] = px[2] = s[0], px[3] = s[1];
                } else {
                    memcpy(px, palette + (size_t)s[0] * 4u, 4);
                }
            }
            prev = row;
            cur += stride + 1u;
        }
    }
    free(raw.data);
    if (status != MOTECH_OK) {
        free(rgba);
        return status;
    }
    out->width = w;
    out->height = h;
    out->rgba = rgba;
    return MOTECH_OK;
}
