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

/** What the chunks of a file say, and the layout that follows from it. */
typedef struct Png {
    uint32_t width, height;
    int depth, ctype, interlace;
    bool seen_header, seen_palette;
    uint8_t palette[256 * 4];
    uint8_t *idat; /* the compressed scanlines */
    size_t idat_size;
    bool packed;     /* two samples a byte, the left one in the high bits */
    size_t channels; /* bytes of a pixel, or 1 */
    size_t stride;   /* bytes of a scanline without its filter */
} Png;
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
 * Copies one match of the output onto its end.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the stream, after the length symbol
 * @param o the output
 * @param dist the table of the distances
 * @param sym the length symbol, counted from the first one
 */
static int copy_match(Bits *b, Out *o, const Huffman *dist, int sym)
{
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
    return 0;
}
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
        const int sym = huff_decode(b, lit);
        if (sym < 0)
            return -1;
        if (sym == 256)
            return 0;
        const int put = sym < 256 ? out_put(o, (uint8_t)sym) : copy_match(b, o, dist, sym - 257);
        if (put)
            return put;
    }
}
/**
 * Copies one stored block.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the stream, after the block type
 * @param o the output
 */
static int inflate_stored(Bits *b, Out *o)
{
    b->hold = 0;
    b->count = 0;
    if (b->at + 4 > b->size)
        return -1;
    const unsigned len = (unsigned)b->data[b->at] | (unsigned)b->data[b->at + 1] << 8u;
    const unsigned nlen = (unsigned)b->data[b->at + 2] | (unsigned)b->data[b->at + 3] << 8u;
    b->at += 4;
    if ((len ^ 0xFFFFu) != nlen || b->at + len > b->size)
        return -1;
    for (unsigned i = 0; i < len; i++) {
        const int put = out_put(o, b->data[b->at++]);
        if (put)
            return put;
    }
    return 0;
}
/**
 * Inflates one block that uses the fixed tables of the format.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the stream, after the block type
 * @param o the output
 */
static int inflate_fixed(Bits *b, Out *o)
{
    uint8_t length[288];
    memset(length, 8, 144);
    memset(length + 144, 9, 112);
    memset(length + 256, 7, 24);
    memset(length + 280, 8, 8);
    Huffman lit, dist;
    huff_build(&lit, length, 288);
    memset(length, 5, 30);
    huff_build(&dist, length, 30);
    return inflate_codes(b, o, &lit, &dist);
}
/**
 * Reads the table that the code lengths of a dynamic block are coded with.
 * @return 0 on success, -1 on corrupt data
 * @param b the stream
 * @param count the number of lengths the block names
 * @param code receives the table
 */
static int length_code_read(Bits *b, int count, Huffman *code)
{
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t length[19] = {0};
    for (int i = 0; i < count; i++) {
        const int v = bits_take(b, 3);
        if (v < 0)
            return -1;
        length[order[i]] = (uint8_t)v;
    }
    return huff_build(code, length, 19);
}
/**
 * Reads the code lengths of a dynamic block.
 * @return 0 on success, -1 on corrupt data
 * @param b the stream
 * @param code the table the lengths are coded with
 * @param lens receives the lengths
 * @param total the number of lengths
 */
static int lengths_read(Bits *b, const Huffman *code, uint8_t *lens, int total)
{
    /* The symbols 16, 17 and 18 repeat a length: the bits that hold the count and the least count. */
    static const uint8_t repeat_bits[3] = {2, 3, 7};
    static const uint8_t repeat_base[3] = {3, 3, 11};
    int index = 0;
    while (index < total) {
        const int sym = huff_decode(b, code);
        if (sym < 0)
            return -1;
        if (sym < 16) {
            lens[index++] = (uint8_t)sym;
            continue;
        }
        if (sym == 16 && index == 0)
            return -1;
        const uint8_t value = sym == 16 ? lens[index - 1] : 0;
        const int extra = bits_take(b, repeat_bits[sym - 16]);
        if (extra < 0)
            return -1;
        const int rep = extra + repeat_base[sym - 16];
        if (index + rep > total)
            return -1;
        memset(lens + index, value, (size_t)rep);
        index += rep;
    }
    return 0;
}
/**
 * Inflates one block that brings its own tables.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the stream, after the block type
 * @param o the output
 */
static int inflate_dynamic(Bits *b, Out *o)
{
    const int nlen = bits_take(b, 5), ndist = bits_take(b, 5), ncode = bits_take(b, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0)
        return -1;
    const int nl = nlen + 257, nd = ndist + 1;
    if (nl > 286 || nd > 30)
        return -1;
    Huffman code;
    if (length_code_read(b, ncode + 4, &code))
        return -1;
    uint8_t lens[320];
    memset(lens, 0, sizeof lens);
    if (lengths_read(b, &code, lens, nl + nd))
        return -1;
    Huffman lit, dist;
    if (huff_build(&lit, lens, nl) || huff_build(&dist, lens + nl, nd))
        return -1;
    return inflate_codes(b, o, &lit, &dist);
}
/**
 * Inflates one block of any type.
 * @return 0 on success, -1 on corrupt data, -2 on memory failure
 * @param b the stream, after the block type
 * @param o the output
 * @param type the block type
 */
static int inflate_block(Bits *b, Out *o, int type)
{
    switch (type) {
    case 0: return inflate_stored(b, o);
    case 1: return inflate_fixed(b, o);
    case 2: return inflate_dynamic(b, o);
    default: return -1;
    }
}
/**
 * Checks the two bytes that head a zlib stream: deflate, a whole check value and no preset dictionary.
 * @return true for a head this decoder reads
 * @param data the stream, at least two bytes
 */
static bool zlib_headed(const uint8_t *data)
{
    const unsigned method = data[0], flags = data[1];
    return (method & 0x0Fu) == 8u && ((method << 8u) | flags) % 31u == 0 && (flags & 0x20u) == 0;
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
    if (size < 6 || !zlib_headed(data))
        return -1;
    Bits b = {data + 2, size - 2, 0, 0, 0};
    int last;
    do {
        last = bits_take(&b, 1);
        const int type = bits_take(&b, 2);
        if (last < 0 || type < 0)
            return -1;
        const int r = inflate_block(&b, o, type);
        if (r)
            return r;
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
 * Reads the header chunk.
 * @param png receives the size and the form of the image
 * @param body the 13 bytes of the chunk
 * @return MOTECH_OK or MOTECH_ERR_FORMAT
 */
static int read_header(Png *png, const uint8_t *body)
{
    png->width = be32(body);
    png->height = be32(body + 4);
    png->depth = body[8];
    png->ctype = body[9];
    png->interlace = body[12];
    if (body[10] != 0 || body[11] != 0) /* PNG defines one compression and one filter method */
        return MOTECH_ERR_FORMAT;
    png->seen_header = true;
    return MOTECH_OK;
}
/**
 * Reads the colors of the palette chunk, each opaque.
 * @param png receives them
 * @param body the chunk
 * @param len its length, a multiple of three up to 768
 */
static void read_palette(Png *png, const uint8_t *body, uint32_t len)
{
    png->seen_palette = true;
    for (size_t i = 0; i < len / 3; i++) {
        memcpy(png->palette + i * 4, body + i * 3, 3);
        png->palette[i * 4 + 3] = 255;
    }
}
/**
 * Appends one chunk of the compressed image.
 * @param png receives it
 * @param body the chunk
 * @param len its length, at least one, since realloc to size 0 is undefined
 * @return MOTECH_OK or MOTECH_ERR_NOMEM
 */
static int append_data(Png *png, const uint8_t *body, uint32_t len)
{
    uint8_t *grown = realloc(png->idat, png->idat_size + len);
    if (!grown)
        return MOTECH_ERR_NOMEM;
    png->idat = grown;
    memcpy(png->idat + png->idat_size, body, len);
    png->idat_size += len;
    return MOTECH_OK;
}
/**
 * Reads one chunk. A chunk that the decoder does not know is left out.
 * @param png receives what it holds
 * @param type the four letters of the chunk
 * @param body the bytes of the chunk
 * @param len their count
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int read_chunk(Png *png, const uint8_t *type, const uint8_t *body, uint32_t len)
{
    if (memcmp(type, "IHDR", 4) == 0 && len == 13)
        return read_header(png, body);
    if (memcmp(type, "IDAT", 4) == 0 && len > 0)
        return append_data(png, body, len);
    const bool whole_colors = len % 3 == 0 && len <= 768;
    if (memcmp(type, "PLTE", 4) == 0 && whole_colors)
        read_palette(png, body, len);
    if (memcmp(type, "tRNS", 4) == 0 && png->ctype == 3)
        for (uint32_t i = 0; i < len && i < 256; i++)
            png->palette[i * 4 + 3] = body[i];
    return MOTECH_OK;
}
/**
 * Reads every chunk up to the end chunk or the end of the file.
 * @param png receives what they hold
 * @param p the file
 * @param size its length
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int read_chunks(Png *png, const uint8_t *p, size_t size)
{
    size_t at = 8;
    while (at + 12 <= size) {
        const uint32_t len = be32(p + at);
        const uint8_t *type = p + at + 4;
        if (len > size - at - 12)
            return MOTECH_ERR_FORMAT;
        if (memcmp(type, "IEND", 4) == 0)
            return MOTECH_OK;
        const int status = read_chunk(png, type, p + at + 8, len);
        if (status != MOTECH_OK)
            return status;
        at += 12 + (size_t)len;
    }
    return MOTECH_OK;
}
/**
 * Gives the bytes of one pixel, or of one sample of a packed image.
 * @param ctype the color type of the header
 * @return the count, 0 for a type PNG does not have
 */
static size_t channels_of(int ctype)
{
    switch (ctype) {
    case 0:
    case 3: return 1;
    case 2: return 3;
    case 4: return 2;
    case 6: return 4;
    default: return 0;
    }
}
/**
 * Tells whether the chunks hold a header with a size the decoder takes and some of the image.
 * @param png the image
 * @return true for both
 */
static bool whole_image(const Png *png)
{
    const bool sized = png->width != 0 && png->height != 0;
    const bool bounded = png->width <= 16384u && png->height <= 16384u;
    const bool filled = png->seen_header && png->idat;
    return filled && sized && bounded;
}
/**
 * Checks that the chunks make an image the decoder reads, and works out its layout.
 * @param png the image, which receives packed, channels and stride
 * @return MOTECH_OK, MOTECH_ERR_FORMAT or MOTECH_ERR_UNSUPPORTED
 */
static int check_form(Png *png)
{
    if (!whole_image(png))
        return MOTECH_ERR_FORMAT;
    const bool indexed = png->ctype == 0 || png->ctype == 3;
    png->packed = png->depth == 4 && indexed;
    const bool known_depth = png->depth == 8 || png->packed;
    if (png->interlace != 0 || !known_depth)
        return MOTECH_ERR_UNSUPPORTED;
    png->channels = channels_of(png->ctype);
    const bool colorless = png->ctype == 3 && !png->seen_palette;
    if (png->channels == 0 || colorless)
        return MOTECH_ERR_FORMAT;
    png->stride = png->packed ? ((size_t)png->width + 1u) / 2u : (size_t)png->width * png->channels;
    return MOTECH_OK;
}
/**
 * Inflates the scanlines of the image.
 * @param png the image
 * @param raw receives them, also on failure
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int inflate_rows(const Png *png, Out *raw)
{
    raw->limit = (png->stride + 1u) * (size_t)png->height;
    const int r = zlib_inflate(png->idat, png->idat_size, raw);
    if (r == -2)
        return MOTECH_ERR_NOMEM;
    return r == 0 && raw->size == raw->limit ? MOTECH_OK : MOTECH_ERR_FORMAT;
}
/**
 * Undoes the filter of one scanline in place.
 * @param png the image
 * @param filter the filter that heads the scanline
 * @param row the bytes of the scanline
 * @param prev the scanline above, or nullptr for the first one
 * @return false for a filter PNG does not have
 */
static bool unfilter_row(const Png *png, int filter, uint8_t *row, const uint8_t *prev)
{
    const size_t channels = png->channels;
    for (size_t i = 0; i < png->stride; i++) {
        const bool left = i >= channels;
        const int a = left ? row[i - channels] : 0;
        const int b = prev ? prev[i] : 0;
        const int c = prev && left ? prev[i - channels] : 0;
        int v = row[i];
        switch (filter) {
        case 0: break;
        case 1: v += a; break;
        case 2: v += b; break;
        case 3: v += (a + b) / 2; break;
        case 4: v += paeth(a, b, c); break;
        default: return false;
        }
        row[i] = (uint8_t)v;
    }
    return true;
}
/**
 * Writes one pixel as RGBA8.
 * @param png the image
 * @param s the samples of the pixel, one byte each
 * @param px receives the pixel
 */
static void write_pixel(const Png *png, const uint8_t *s, uint8_t *px)
{
    switch (png->ctype) {
    case 0:
        memset(px, s[0], 3);
        px[3] = 255;
        break;
    case 2:
        memcpy(px, s, 3);
        px[3] = 255;
        break;
    case 4:
        memset(px, s[0], 3);
        px[3] = s[1];
        break;
    case 6: memcpy(px, s, 4); break;
    default: memcpy(px, png->palette + (size_t)s[0] * 4u, 4); break;
    }
}
/**
 * Writes one unfiltered scanline as RGBA8.
 * @param png the image
 * @param row the bytes of the scanline
 * @param dst receives the pixels
 */
static void write_row(const Png *png, const uint8_t *row, uint8_t *dst)
{
    for (uint32_t x = 0; x < png->width; x++) {
        uint8_t *px = dst + (size_t)x * 4u;
        if (!png->packed) {
            write_pixel(png, row + (size_t)x * png->channels, px);
            continue;
        }
        const uint8_t nibble = (uint8_t)(x & 1u ? row[x / 2u] % 16u : row[x / 2u] / 16u);
        const uint8_t sample = png->ctype == 0 ? (uint8_t)(nibble * 17u) : nibble; /* gray 15 is full white */
        write_pixel(png, &sample, px);
    }
}
/**
 * Turns the inflated scanlines into pixels.
 * @param png the image
 * @param raw the scanlines, unfiltered in place
 * @param rgba receives width by height pixels
 * @return MOTECH_OK or MOTECH_ERR_FORMAT
 */
static int write_image(const Png *png, uint8_t *raw, uint8_t *rgba)
{
    const uint8_t *prev = NULL;
    for (uint32_t y = 0; y < png->height; y++) {
        uint8_t *row = raw + 1;
        if (!unfilter_row(png, raw[0], row, prev))
            return MOTECH_ERR_FORMAT;
        write_row(png, row, rgba + (size_t)y * (size_t)png->width * 4u);
        prev = row;
        raw += png->stride + 1u;
    }
    return MOTECH_OK;
}
/**
 * Inflates the image and turns it into pixels.
 * @param png the image, checked
 * @param rgba receives the pixels, which the caller frees, or NULL on failure
 * @return MOTECH_OK or a negative MoTechStatus
 */
static int decode_pixels(const Png *png, uint8_t **rgba)
{
    *rgba = NULL;
    Out raw = {0};
    uint8_t *pixels = NULL;
    int status = inflate_rows(png, &raw);
    if (status == MOTECH_OK) {
        pixels = malloc((size_t)png->width * (size_t)png->height * 4u);
        status = pixels ? write_image(png, raw.data, pixels) : MOTECH_ERR_NOMEM;
    }
    free(raw.data);
    if (status != MOTECH_OK) {
        free(pixels);
        return status;
    }
    *rgba = pixels;
    return MOTECH_OK;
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
    if (size < 8 + 12 || memcmp(data, sig, 8) != 0)
        return MOTECH_ERR_FORMAT;
    Png png = {.ctype = -1};
    uint8_t *rgba = NULL;
    int status = read_chunks(&png, data, size);
    if (status == MOTECH_OK)
        status = check_form(&png);
    if (status == MOTECH_OK)
        status = decode_pixels(&png, &rgba);
    free(png.idat);
    if (status != MOTECH_OK)
        return status;
    out->width = png.width;
    out->height = png.height;
    out->rgba = rgba;
    return MOTECH_OK;
}
