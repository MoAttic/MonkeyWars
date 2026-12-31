/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_png.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "code/qcommon/com_crc32.h"

size_t inst_png_stride(uint32_t width, unsigned depth, unsigned type) {
    size_t channels;
    if (!width || width > INST_PNG_MAX_SIDE)
        return 0;
    const bool one_sample = type == INST_PNG_GRAY || type == INST_PNG_INDEXED;
    const bool packable = depth == 4 || depth == 8;
    if (one_sample && packable)
        channels = 1;
    else if (type == INST_PNG_RGB && depth == 8)
        channels = 3;
    else if (type == INST_PNG_RGBA && depth == 8)
        channels = 4;
    else
        return 0;
    return ((size_t)width * channels * depth + 7) / 8;
}

/* Carries an Adler-32 on over more bytes, 1 for none before. */
static uint32_t adler32_add(uint32_t adler, const uint8_t *p, size_t n) {
    enum { RUN = 5552 }; /* the most bytes whose sums stay inside 32 bits, so the remainder is taken once for each run */
    uint32_t a = adler & 0xffffu, b = adler >> 16;
    while (n) {
        const size_t run = n < RUN ? n : RUN;
        for (size_t i = 0; i < run; ++i) {
            a += p[i];
            b += a;
        }
        a %= 65521;
        b %= 65521;
        p += run;
        n -= run;
    }
    return b << 16 | a;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Ends the chunk at p whose length bytes of data are in place: its length, type and CRC. Returns the end. */
static uint8_t *end_chunk(uint8_t *p, const char *type, size_t length) {
    put32(p, (uint32_t)length);
    memcpy(p + 4, type, 4);
    put32(p + 8 + length, Com_Crc32(0, p + 4, 4 + length));
    return p + 12 + length;
}

/* One chunk at p: length, type, data, CRC. Returns the end. */
static uint8_t *put_chunk(uint8_t *p, const char *type, const uint8_t *data, size_t length) {
    if (length)
        memcpy(p + 8, data, length);
    return end_chunk(p, type, length);
}

enum { STORED_MOST = 65535 }; /* the bytes one stored deflate block holds */

/* A run of stored deflate blocks being written. */
typedef struct {
    uint8_t *at;
    size_t left, room; /* the bytes still to come, and those the open block still takes */
    uint32_t adler;
} Stored;

static void put_stored(Stored *s, const uint8_t *bytes, size_t n) {
    s->adler = adler32_add(s->adler, bytes, n);
    while (n) {
        if (!s->room) {
            s->room = s->left < STORED_MOST ? s->left : STORED_MOST;
            *s->at++ = s->room == s->left;
            *s->at++ = (uint8_t)s->room;
            *s->at++ = (uint8_t)(s->room >> 8);
            *s->at++ = (uint8_t)~s->room;
            *s->at++ = (uint8_t)(~s->room >> 8);
        }
        const size_t take = n < s->room ? n : s->room;
        memcpy(s->at, bytes, take);
        s->at += take;
        s->room -= take;
        s->left -= take;
        bytes += take;
        n -= take;
    }
}

/* True when the pixels of the picture can be written with this stride. */
static bool pixels_writable(const InstPng *png, size_t stride) {
    const bool strided = stride && stride == png->stride;
    const bool tall = png->height && png->height <= INST_PNG_MAX_SIDE;
    return strided && tall && png->rows;
}

/* True when the palette, its alpha and the private chunk can be written. */
static bool chunks_writable(const InstPng *png) {
    if (png->type == INST_PNG_INDEXED) {
        const bool counted = png->palette_count && png->palette_count <= (size_t)1 << png->depth;
        if (!counted || png->alpha_count > png->palette_count)
            return false;
    } else if (png->palette_count || png->alpha_count) {
        return false;
    }
    const bool unbacked = png->extra_size && !png->extra;
    return png->extra_size <= INST_PNG_MAX_EXTRA && !unbacked;
}

int inst_png_write(const InstPng *png, uint8_t **out, size_t *size) {
    *out = NULL;
    *size = 0;
    size_t stride = inst_png_stride(png->width, png->depth, png->type);
    if (!pixels_writable(png, stride) || !chunks_writable(png))
        return -1;
    size_t raw = (stride + 1) * png->height;
    size_t blocks = (raw + STORED_MOST - 1) / STORED_MOST;
    size_t z = 2 + raw + 5 * blocks + 4;
    const size_t palette_bytes = png->palette_count ? 12 + 3 * png->palette_count : 0;
    const size_t alpha_bytes = png->alpha_count ? 12 + png->alpha_count : 0;
    const size_t extra_bytes = png->extra_size ? 12 + png->extra_size : 0;
    size_t total = 8 + 25 + palette_bytes + alpha_bytes + extra_bytes + 12 + z + 12;
    uint8_t *file = malloc(total);
    if (!file)
        return -1;
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    memcpy(file, signature, 8);
    uint8_t header[13];
    put32(header, png->width);
    put32(header + 4, png->height);
    header[8] = png->depth;
    header[9] = png->type;
    header[10] = header[11] = header[12] = 0;
    uint8_t *p = put_chunk(file + 8, "IHDR", header, 13);
    if (png->palette_count)
        p = put_chunk(p, "PLTE", png->palette, 3 * png->palette_count);
    if (png->alpha_count)
        p = put_chunk(p, "tRNS", png->alpha, png->alpha_count);
    if (png->extra_size)
        p = put_chunk(p, "rwPd", png->extra, png->extra_size);
    /* The pixels go to their place in the file at once, as big pictures by the thousand are copied here. */
    p[8] = 0x78;
    p[9] = 0x01;
    Stored pixels = {.at = p + 10, .left = raw, .adler = 1};
    for (uint32_t y = 0; y < png->height; ++y) {
        static const uint8_t unfiltered = 0;
        put_stored(&pixels, &unfiltered, 1);
        put_stored(&pixels, png->rows + y * stride, stride);
    }
    put32(pixels.at, pixels.adler);
    p = end_chunk(p, "IDAT", z);
    p = put_chunk(p, "IEND", NULL, 0);
    *out = file;
    *size = (size_t)(p - file);
    return 0;
}

typedef struct {
    const uint8_t *in;
    size_t in_size, in_at;
    unsigned bit_buffer, bit_count;
    uint8_t *out;
    size_t out_size, out_at;
} Inflate;

typedef struct {
    short count[16];
    short symbol[288];
} Huffman;

static int bits(Inflate *s, unsigned need) {
    unsigned long value = s->bit_buffer;
    while (s->bit_count < need) {
        if (s->in_at == s->in_size)
            return -1;
        value |= (unsigned long)s->in[s->in_at++] << s->bit_count;
        s->bit_count += 8;
    }
    s->bit_buffer = (unsigned)(value >> need);
    s->bit_count -= need;
    return (int)(value & ((1ul << need) - 1));
}

static int decode(Inflate *s, const Huffman *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
        int bit = bits(s, 1);
        if (bit < 0)
            return -1;
        code |= bit;
        int count = h->count[len];
        if (code - count < first)
            return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -2;
}

/* Builds a canonical code from the symbols' lengths. 0 for a complete code, > 0 for an incomplete one, < 0 for an
 * over subscribed one. */
static int construct(Huffman *h, const short *length, int n) {
    short offsets[16];
    for (int len = 0; len <= 15; ++len)
        h->count[len] = 0;
    for (int symbol = 0; symbol < n; ++symbol)
        h->count[length[symbol]]++;
    if (h->count[0] == n)
        return 0;
    int left = 1;
    for (int len = 1; len <= 15; ++len) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0)
            return left;
    }
    offsets[1] = 0;
    for (int len = 1; len < 15; ++len)
        offsets[len + 1] = (short)(offsets[len] + h->count[len]);
    for (int symbol = 0; symbol < n; ++symbol)
        if (length[symbol])
            h->symbol[offsets[length[symbol]]++] = (short)symbol;
    return left;
}

static int codes(Inflate *s, const Huffman *lengths, const Huffman *distances) {
    static const short length_base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                          31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const short length_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                           2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const short distance_base[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                            33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                            1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const short distance_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                             6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
        int symbol = decode(s, lengths);
        if (symbol < 0)
            return -1;
        if (symbol < 256) {
            if (s->out_at == s->out_size)
                return -1;
            s->out[s->out_at++] = (uint8_t)symbol;
        } else if (symbol == 256) {
            return 0;
        } else {
            symbol -= 257;
            if (symbol >= 29)
                return -1;
            int extra = bits(s, (unsigned)length_extra[symbol]);
            if (extra < 0)
                return -1;
            size_t length = (size_t)(length_base[symbol] + extra);
            symbol = decode(s, distances);
            if (symbol < 0 || symbol >= 30)
                return -1;
            extra = bits(s, (unsigned)distance_extra[symbol]);
            if (extra < 0)
                return -1;
            size_t distance = (size_t)(distance_base[symbol] + extra);
            if (distance > s->out_at || length > s->out_size - s->out_at)
                return -1;
            for (size_t i = 0; i < length; ++i, ++s->out_at)
                s->out[s->out_at] = s->out[s->out_at - distance];
        }
    }
}

static int stored(Inflate *s) {
    s->bit_buffer = 0;
    s->bit_count = 0;
    if (s->in_size - s->in_at < 4)
        return -1;
    unsigned len = s->in[s->in_at] | (unsigned)s->in[s->in_at + 1] << 8;
    unsigned inverse = s->in[s->in_at + 2] | (unsigned)s->in[s->in_at + 3] << 8;
    s->in_at += 4;
    if (len != (~inverse & 0xffffu) || len > s->in_size - s->in_at || len > s->out_size - s->out_at)
        return -1;
    memcpy(s->out + s->out_at, s->in + s->in_at, len);
    s->in_at += len;
    s->out_at += len;
    return 0;
}

static int fixed(Inflate *s) {
    Huffman lengths, distances;
    short length[288];
    int symbol = 0;
    for (; symbol < 144; ++symbol)
        length[symbol] = 8;
    for (; symbol < 256; ++symbol)
        length[symbol] = 9;
    for (; symbol < 280; ++symbol)
        length[symbol] = 7;
    for (; symbol < 288; ++symbol)
        length[symbol] = 8;
    construct(&lengths, length, 288);
    for (symbol = 0; symbol < 30; ++symbol)
        length[symbol] = 5;
    construct(&distances, length, 30);
    return codes(s, &lengths, &distances);
}

/* How often the repeat symbol 16, 17 or 18 repeats, or -1 when the input ends. */
static int repeat_count(Inflate *s, int symbol) {
    const unsigned width = symbol == 16 ? 2 : 3;
    const int base = symbol == 18 ? 11 : 3;
    const int repeat = bits(s, symbol == 18 ? 7 : width);
    return repeat < 0 ? repeat : repeat + base;
}

/* The run length coded code lengths of a dynamic block: total of them into length. */
static int code_lengths(Inflate *s, const Huffman *lengths, short *length, int total) {
    int index = 0;
    while (index < total) {
        int symbol = decode(s, lengths);
        if (symbol < 0)
            return -1;
        if (symbol < 16) {
            length[index++] = (short)symbol;
        } else {
            int previous = 0;
            if (symbol == 16) {
                if (!index)
                    return -1;
                previous = length[index - 1];
            }
            int repeat = repeat_count(s, symbol);
            if (repeat < 0 || index + repeat > total)
                return -1;
            while (repeat--)
                length[index++] = (short)previous;
        }
    }
    return 0;
}

/* Builds a code that is complete, or incomplete with a single symbol. */
static bool build_code(Huffman *h, const short *length, int n) {
    const int error = construct(h, length, n);
    if (error < 0)
        return false;
    return !error || n - h->count[0] == 1;
}

static int dynamic(Inflate *s) {
    static const short order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    short length[320];
    Huffman lengths, distances;
    int nlen = bits(s, 5), ndist = bits(s, 5), ncode = bits(s, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0)
        return -1;
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > 286 || ndist > 30)
        return -1;
    int index = 0;
    for (; index < ncode; ++index) {
        int value = bits(s, 3);
        if (value < 0)
            return -1;
        length[order[index]] = (short)value;
    }
    for (; index < 19; ++index)
        length[order[index]] = 0;
    if (construct(&lengths, length, 19) != 0)
        return -1;
    if (code_lengths(s, &lengths, length, nlen + ndist) || !length[256])
        return -1;
    if (!build_code(&lengths, length, nlen) || !build_code(&distances, length + nlen, ndist))
        return -1;
    return codes(s, &lengths, &distances);
}

/* True for a zlib head of a deflate stream without a preset dictionary. */
static bool zlib_head(const uint8_t *in, size_t in_size) {
    if (in_size < 6)
        return false;
    const bool deflate = (in[0] & 15) == 8 && (in[0] >> 4) <= 7;
    const bool checked = !(((unsigned)in[0] << 8 | in[1]) % 31);
    return deflate && checked && !(in[1] & 0x20);
}

static int inflate_block(Inflate *s, int type) {
    if (type == 0)
        return stored(s);
    if (type == 1)
        return fixed(s);
    return type == 2 ? dynamic(s) : -1;
}

/* A zlib stream into out, which it must fill exactly. */
static int inflate_zlib(const uint8_t *in, size_t in_size, uint8_t *out, size_t out_size) {
    if (!zlib_head(in, in_size))
        return -1;
    Inflate s = {in + 2, in_size - 2, 0, 0, 0, out, out_size, 0};
    int last;
    do {
        last = bits(&s, 1);
        int type = bits(&s, 2);
        if (last < 0 || type < 0)
            return -1;
        if (inflate_block(&s, type))
            return -1;
    } while (!last);
    if (s.out_at != out_size || in_size - 2 - s.in_at != 4)
        return -1;
    return adler32_add(1, out, out_size) == get32(in + 2 + s.in_at) ? 0 : -1;
}

static int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc)
        return a;
    return pb <= pc ? b : c;
}

/* Undoes the filters in place: rows of 1 filter byte then stride bytes, into the rows of the image. */
static int unfilter(const uint8_t *raw, uint8_t *rows, size_t stride, uint32_t height, size_t bpp) {
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t *in = raw + y * (stride + 1);
        uint8_t *row = rows + y * stride;
        const uint8_t *up = y ? row - stride : NULL;
        if (in[0] > 4)
            return -1;
        for (size_t x = 0; x < stride; ++x) {
            const int left = x >= bpp ? row[x - bpp] : 0;
            const int above = up ? up[x] : 0;
            const int corner = up && x >= bpp ? up[x - bpp] : 0;
            int predictor;
            switch (in[0]) {
            case 0:
                predictor = 0;
                break;
            case 1:
                predictor = left;
                break;
            case 2:
                predictor = above;
                break;
            case 3:
                predictor = (left + above) / 2;
                break;
            default:
                predictor = paeth(left, above, corner);
                break;
            }
            row[x] = (uint8_t)(in[x + 1] + predictor);
        }
    }
    return 0;
}

void inst_png_free(InstPng *png) {
    if (png) {
        free(png->rows);
        free(png->extra);
        *png = (InstPng){0};
    }
}

/* What the chunks read so far hold. */
typedef struct {
    uint8_t *idat;
    size_t idat_size;
    bool header, data, ended, data_over, have_palette;
} Chunks;

static bool take_header(InstPng *png, const uint8_t *body) {
    png->width = get32(body);
    png->height = get32(body + 4);
    png->depth = body[8];
    png->type = body[9];
    png->stride = png->width > INST_PNG_MAX_SIDE ? 0 : inst_png_stride(png->width, png->depth, png->type);
    const bool sized = png->stride && png->height && png->height <= INST_PNG_MAX_SIDE;
    const bool plain = !body[10] && !body[11] && !body[12];
    return sized && plain;
}

static bool take_data(Chunks *c, const InstPng *png, const uint8_t *body, uint32_t length) {
    const bool unpaletted = png->type == INST_PNG_INDEXED && !c->have_palette;
    if (c->data_over || unpaletted)
        return false;
    uint8_t *more = realloc(c->idat, c->idat_size + length + 1);
    if (!more)
        return false;
    c->idat = more;
    memcpy(c->idat + c->idat_size, body, length);
    c->idat_size += length;
    c->data = true;
    return true;
}

static bool take_palette(Chunks *c, InstPng *png, const uint8_t *body, uint32_t length) {
    const bool placed = png->type == INST_PNG_INDEXED && !c->have_palette && !c->data;
    const bool sized = length && !(length % 3) && length <= 3u << png->depth;
    if (!placed || !sized)
        return false;
    memcpy(png->palette, body, length);
    png->palette_count = length / 3;
    c->have_palette = true;
    return true;
}

static bool take_alpha(const Chunks *c, InstPng *png, const uint8_t *body, uint32_t length) {
    const bool placed = png->type == INST_PNG_INDEXED && c->have_palette;
    const bool first = !c->data && !png->alpha_count;
    const bool sized = length && length <= png->palette_count;
    if (!placed || !first || !sized)
        return false;
    memcpy(png->alpha, body, length);
    png->alpha_count = length;
    return true;
}

static bool take_extra(const Chunks *c, InstPng *png, const uint8_t *body, uint32_t length) {
    const bool misplaced = png->extra || c->data;
    if (misplaced || !length || length > INST_PNG_MAX_EXTRA)
        return false;
    png->extra = malloc(length);
    if (!png->extra)
        return false;
    memcpy(png->extra, body, length);
    png->extra_size = length;
    return true;
}

/* A chunk after the header that holds no pixels. */
static bool take_other(Chunks *c, InstPng *png, const uint8_t *type, const uint8_t *body, uint32_t length) {
    if (c->data)
        c->data_over = true;
    if (!memcmp(type, "IEND", 4)) {
        c->ended = !length;
        return c->ended;
    }
    if (!memcmp(type, "PLTE", 4))
        return take_palette(c, png, body, length);
    if (!memcmp(type, "tRNS", 4))
        return take_alpha(c, png, body, length);
    if (!memcmp(type, "rwPd", 4))
        return take_extra(c, png, body, length);
    return type[0] & 0x20; /* a critical chunk this reader does not know is refused */
}

static bool take_chunk(Chunks *c, InstPng *png, const uint8_t *type, const uint8_t *body, uint32_t length) {
    if (!c->header) {
        if (memcmp(type, "IHDR", 4) || length != 13)
            return false;
        c->header = take_header(png, body);
        return c->header;
    }
    if (!memcmp(type, "IDAT", 4))
        return take_data(c, png, body, length);
    return take_other(c, png, type, body, length);
}

/* Reads every chunk of the file, which must end with the end chunk. */
static bool read_chunks(Chunks *c, InstPng *png, const uint8_t *bytes, size_t size) {
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    if (size < 8 || memcmp(bytes, signature, 8))
        return false;
    size_t at = 8;
    while (at < size && !c->ended) {
        if (size - at < 12)
            return false;
        uint32_t length = get32(bytes + at);
        const uint8_t *type = bytes + at + 4, *body = bytes + at + 8;
        if (length > size - at - 12 || get32(body + length) != Com_Crc32(0, type, 4 + (size_t)length))
            return false;
        at += 12 + (size_t)length;
        if (!take_chunk(c, png, type, body, length))
            return false;
    }
    const bool complete = c->header && c->data && c->ended;
    const bool unpaletted = png->type == INST_PNG_INDEXED && !c->have_palette;
    return complete && at == size && !unpaletted;
}

/* Inflates and unfilters the pixels into the rows of the picture. */
static bool read_rows(const Chunks *c, InstPng *png) {
    size_t raw_size = (png->stride + 1) * png->height;
    uint8_t *raw = malloc(raw_size);
    png->rows = malloc(png->stride * png->height);
    unsigned bpp = 1;
    if (png->type != INST_PNG_INDEXED && png->type != INST_PNG_GRAY)
        bpp = png->type == INST_PNG_RGB ? 3 : 4;
    const bool room = raw && png->rows;
    const bool good = room && !inflate_zlib(c->idat, c->idat_size, raw, raw_size) &&
                      !unfilter(raw, png->rows, png->stride, png->height, bpp);
    free(raw);
    return good;
}

int inst_png_read(const uint8_t *bytes, size_t size, InstPng *png) {
    *png = (InstPng){0};
    Chunks chunks = {0};
    const bool good = read_chunks(&chunks, png, bytes, size) && read_rows(&chunks, png);
    free(chunks.idat);
    if (!good)
        inst_png_free(png);
    return good ? 0 : -1;
}
