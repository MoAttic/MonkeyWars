/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_sprite.h"
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define RNC_HEADER_BYTES 18u
#define RNC_UNPACK_LIMIT (16u * 1024u * 1024u)

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) | ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static uint16_t be16(const uint8_t *p) {
    return (uint16_t)(((unsigned)p[0] << 8U) | (unsigned)p[1]);
}

uint16_t inst_rnc_crc16(const uint8_t *data, size_t size) {
    uint32_t crc = 0;
    for (size_t i = 0; i < size; ++i) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 1U) ? ((crc >> 1U) ^ 0xA001U) : (crc >> 1U);
    }
    return (uint16_t)crc;
}

/* ---- Checked RNC1 / RNC2 unpacker (no exits, no longjmp) ---- */
typedef struct {
    uint16_t mask, code;
    uint8_t bits, symbol;
} Rnc1Leaf;

typedef struct {
    Rnc1Leaf leaf[16];
    int count;
} Rnc1Table;

typedef struct {
    const uint8_t *p, *end, *data_end;
    uint32_t buf;
    unsigned cnt;
} Rnc1Bits;

static uint32_t rnc1_byte(const Rnc1Bits *b, const uint8_t *at) {
    return at < b->data_end ? *at : 0u;
}

static uint32_t rnc1_word(const Rnc1Bits *b) {
    return b->p + 2 <= b->end ? rnc1_byte(b, b->p) | (rnc1_byte(b, b->p + 1) << 8U) : 0u;
}

static bool rnc1_get(Rnc1Bits *b, unsigned n, uint32_t *out) {
    while (b->cnt < n) {
        if (b->p + 2 > b->end)
            return false;
        b->buf |= rnc1_word(b) << b->cnt;
        b->p += 2;
        b->cnt += 16;
    }
    *out = b->buf & ((1u << n) - 1u);
    b->buf >>= n;
    b->cnt -= n;
    return true;
}

static uint32_t rnc1_peek16(const Rnc1Bits *b) {
    return (b->buf | (rnc1_word(b) << b->cnt)) & 0xFFFFU;
}

static bool rnc1_read_table(Rnc1Bits *b, Rnc1Table *t) {
    uint8_t len[32];
    uint32_t n = 0;
    memset(t, 0, sizeof *t);
    if (!rnc1_get(b, 5, &n) || n > 32)
        return false;
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t v = 0;
        if (!rnc1_get(b, 4, &v))
            return false;
        len[i] = (uint8_t)v;
    }
    uint32_t next = 0, step = 0x80000000u;
    for (unsigned bits = 1; bits <= 15; ++bits, step >>= 1U) {
        for (uint32_t i = 0; i < n; ++i) {
            if (len[i] != bits)
                continue;
            if (t->count == 16)
                return false;
            uint32_t rev = 0;
            for (unsigned k = 0; k < bits; ++k)
                if (next & (0x80000000U >> k))
                    rev |= 1U << k;
            t->leaf[t->count++] =
                (Rnc1Leaf){(uint16_t)((1U << bits) - 1U), (uint16_t)rev, (uint8_t)bits, (uint8_t)i};
            next += step;
        }
    }
    return true;
}

static bool rnc1_symbol(Rnc1Bits *b, const Rnc1Table *t, uint32_t *out) {
    const uint32_t w = rnc1_peek16(b);
    int i = 0;
    while (i < t->count && (w & t->leaf[i].mask) != t->leaf[i].code)
        ++i;
    if (i == t->count)
        return false;
    uint32_t discard = 0;
    if (!rnc1_get(b, t->leaf[i].bits, &discard))
        return false;
    uint32_t v = t->leaf[i].symbol;
    if (v >= 2) {
        if (v > 17)
            return false;
        uint32_t extra = 0;
        if (!rnc1_get(b, v - 1U, &extra))
            return false;
        v = (1U << (v - 1U)) | extra;
    }
    *out = v;
    return true;
}

/* The output of an unpacker: from start, written up to at, never past end. */
typedef struct {
    const uint8_t *start;
    uint8_t *at, *end;
} Output;

/* Repeats len bytes that lie dist back, when both stay inside the output. */
static bool copy_back(Output *out, uint32_t dist, uint32_t len) {
    if (dist > (size_t)(out->at - out->start) || len > (size_t)(out->end - out->at))
        return false;
    for (uint32_t k = 0; k < len; ++k, ++out->at)
        *out->at = out->at[-(ptrdiff_t)dist];
    return true;
}

static bool rnc1_literals(Rnc1Bits *b, const Rnc1Table *t, Output *out) {
    uint32_t lit = 0;
    if (!rnc1_symbol(b, t, &lit))
        return false;
    if (lit > (size_t)(out->end - out->at) || lit > (size_t)(b->end - b->p))
        return false;
    for (uint32_t i = 0; i < lit; ++i)
        out->at[i] = (uint8_t)rnc1_byte(b, b->p + i);
    out->at += lit;
    b->p += lit;
    return true;
}

/* One block: its three tables, then runs of literals with a match between each two. */
static bool rnc1_block(Rnc1Bits *b, Output *out) {
    Rnc1Table t[3];
    uint32_t raw_runs = 0;
    const bool tables = rnc1_read_table(b, &t[0]) && rnc1_read_table(b, &t[1]) && rnc1_read_table(b, &t[2]);
    if (!tables || !rnc1_get(b, 16, &raw_runs))
        return false;
    uint32_t runs = (raw_runs - 1U) & 0xFFFFU;
    for (;;) {
        if (!rnc1_literals(b, &t[0], out))
            return false;
        if (!runs--)
            return true;
        uint32_t dist_s = 0, len_s = 0;
        if (!rnc1_symbol(b, &t[1], &dist_s) || !rnc1_symbol(b, &t[2], &len_s))
            return false;
        if (!copy_back(out, dist_s + 1u, len_s + 2u))
            return false;
    }
}

static bool rnc1_unpack(const uint8_t *src, size_t packed_size, uint8_t *dst, size_t unpacked_size) {
    Rnc1Bits b = {src, src + packed_size + 2, src + packed_size, 0, 0};
    Output out = {dst, dst, dst + unpacked_size};
    uint32_t flags = 0;
    if (!rnc1_get(&b, 2, &flags))
        return false;
    do {
        if (!rnc1_block(&b, &out))
            return false;
    } while (out.at < out.end && b.p < b.end - 2);
    return out.at == out.end;
}

typedef struct {
    const uint8_t *p, *end;
    uint32_t buf;
    unsigned cnt;
} Rnc2Bits;

static bool rnc2_byte(Rnc2Bits *b, uint32_t *out) {
    if (b->p >= b->end)
        return false;
    *out = *b->p++;
    return true;
}

static bool rnc2_bit(Rnc2Bits *b, uint32_t *out) {
    if (!b->cnt) {
        if (!rnc2_byte(b, &b->buf))
            return false;
        b->cnt = 8;
    }
    --b->cnt;
    *out = (b->buf >> b->cnt) & 1U;
    return true;
}

static bool rnc2_distance(Rnc2Bits *b, uint32_t *out) {
    uint32_t high = 0, bit = 0, low = 0;
    if (!rnc2_bit(b, &bit))
        return false;
    if (bit) {
        if (!rnc2_bit(b, &high) || !rnc2_bit(b, &bit))
            return false;
        if (bit) {
            uint32_t b1 = 0, b2 = 0;
            if (!rnc2_bit(b, &b1) || !rnc2_bit(b, &b2))
                return false;
            high = high * 2u + 4u + b1;
            if (!b2) {
                uint32_t b3 = 0;
                if (!rnc2_bit(b, &b3))
                    return false;
                high = high * 2u + b3;
            }
        } else if (!high) {
            uint32_t b1 = 0;
            if (!rnc2_bit(b, &b1))
                return false;
            high = b1 + 2u;
        }
    }
    if (!rnc2_byte(b, &low))
        return false;
    *out = (high << 8U) + low + 1U;
    return true;
}

/* What one token of the method 2 stream asks for. */
typedef enum { RNC2_BROKEN, RNC2_DONE, RNC2_WRITTEN, RNC2_MATCH } Rnc2Step;

typedef struct {
    uint32_t len, dist;
} Rnc2Match;

static bool rnc2_literal(Rnc2Bits *b, Output *out) {
    uint32_t v = 0;
    if (out->at == out->end || !rnc2_byte(b, &v))
        return false;
    *out->at++ = (uint8_t)v;
    return true;
}

/* A long run of literals: four bits give its length. */
static bool rnc2_raw_run(Rnc2Bits *b, Output *out) {
    uint32_t len = 0;
    for (int i = 0; i < 4; ++i) {
        uint32_t nb = 0;
        if (!rnc2_bit(b, &nb))
            return false;
        len = len * 2u + nb;
    }
    for (len = (len + 3u) * 4u; len; --len)
        if (!rnc2_literal(b, out))
            return false;
    return true;
}

/* A match of 4 to 8 bytes, or a long run of literals. */
static Rnc2Step rnc2_counted(Rnc2Bits *b, Output *out, Rnc2Match *match) {
    uint32_t b1 = 0, b2 = 0;
    if (!rnc2_bit(b, &b1) || !rnc2_bit(b, &b2))
        return RNC2_BROKEN;
    match->len = 4u + b1;
    if (b2) {
        uint32_t b3 = 0;
        if (!rnc2_bit(b, &b3))
            return RNC2_BROKEN;
        match->len = (match->len - 1u) * 2u + b3;
        if (match->len == 9u)
            return rnc2_raw_run(b, out) ? RNC2_WRITTEN : RNC2_BROKEN;
    }
    return rnc2_distance(b, &match->dist) ? RNC2_MATCH : RNC2_BROKEN;
}

/* A match of 2 bytes, of 3, or of a length byte, which also marks a block end or the stream end. */
static Rnc2Step rnc2_short(Rnc2Bits *b, Rnc2Match *match) {
    uint32_t bit = 0;
    if (!rnc2_bit(b, &bit))
        return RNC2_BROKEN;
    if (!bit) {
        uint32_t d = 0;
        if (!rnc2_byte(b, &d))
            return RNC2_BROKEN;
        match->len = 2u;
        match->dist = d + 1u;
        return RNC2_MATCH;
    }
    if (!rnc2_bit(b, &bit))
        return RNC2_BROKEN;
    match->len = 3u;
    if (bit) {
        uint32_t extra = 0;
        if (!rnc2_byte(b, &extra))
            return RNC2_BROKEN;
        match->len = extra + 8u;
        if (match->len == 8u) {
            if (!rnc2_bit(b, &bit))
                return RNC2_BROKEN;
            return bit ? RNC2_WRITTEN : RNC2_DONE;
        }
    }
    return rnc2_distance(b, &match->dist) ? RNC2_MATCH : RNC2_BROKEN;
}

static Rnc2Step rnc2_token(Rnc2Bits *b, Output *out, Rnc2Match *match) {
    uint32_t bit = 0;
    if (!rnc2_bit(b, &bit))
        return RNC2_BROKEN;
    if (!bit)
        return rnc2_literal(b, out) ? RNC2_WRITTEN : RNC2_BROKEN;
    if (!rnc2_bit(b, &bit))
        return RNC2_BROKEN;
    return bit ? rnc2_short(b, match) : rnc2_counted(b, out, match);
}

static bool rnc2_unpack(const uint8_t *data, size_t packed_size, uint8_t *dst, size_t unpacked_size) {
    Rnc2Bits b = {data, data + packed_size, 0, 0};
    Output out = {dst, dst, dst + unpacked_size};
    uint32_t bit = 0;
    if (!rnc2_bit(&b, &bit) || !rnc2_bit(&b, &bit))
        return false;
    while (out.at < out.end) {
        Rnc2Match match = {0};
        const Rnc2Step step = rnc2_token(&b, &out, &match);
        if (step == RNC2_BROKEN)
            return false;
        if (step == RNC2_DONE)
            break;
        if (step == RNC2_MATCH && !copy_back(&out, match.dist, match.len))
            return false;
    }
    return out.at == out.end;
}

static bool is_rnc(const uint8_t *raw, size_t raw_size) {
    if (raw_size < RNC_HEADER_BYTES || memcmp(raw, "RNC", 3))
        return false;
    return raw[3] == 1 || raw[3] == 2;
}

const uint8_t *inst_rnc_unpack_block(const uint8_t *raw, size_t raw_size, uint8_t **allocated,
                                     size_t *out_size) {
    *allocated = NULL;
    if (is_rnc(raw, raw_size)) {
        const uint32_t unpacked = be32(raw + 4);
        const uint32_t packed = be32(raw + 8);
        const uint16_t want_unpacked_crc = be16(raw + 12);
        const uint16_t want_packed_crc = be16(raw + 14);
        if (!unpacked || unpacked > RNC_UNPACK_LIMIT || packed > raw_size - RNC_HEADER_BYTES)
            return NULL;
        if (inst_rnc_crc16(raw + RNC_HEADER_BYTES, packed) != want_packed_crc)
            return NULL;
        uint8_t *dst = malloc(unpacked);
        if (!dst)
            return NULL;
        const bool ok = (raw[3] == 1)
                            ? rnc1_unpack(raw + RNC_HEADER_BYTES, packed, dst, unpacked)
                            : rnc2_unpack(raw + RNC_HEADER_BYTES, packed, dst, unpacked);
        if (!ok || inst_rnc_crc16(dst, unpacked) != want_unpacked_crc) {
            free(dst);
            return NULL;
        }
        *allocated = dst;
        *out_size = unpacked;
        return dst;
    }
    *out_size = raw_size;
    return raw;
}

/* The tile grid of one frame inside an unpacked bundle. */
typedef struct {
    const uint8_t *buf;
    size_t len, first; /* first is where the first tile block starts */
    uint16_t cols, rows, img_w, img_h;
    uint8_t tag; /* 0 colour tiles with opacity, 1 opacity alone */
} Grid;

/* The decoded picture. */
typedef struct {
    uint8_t *rgba;
    uint32_t w, h;
} Canvas;

/* One tile block and where its top left corner lies in the picture. */
typedef struct {
    const uint8_t *pixels;
    uint32_t x, y, w, h;
} Tile;

static bool find_grid(const uint8_t *buf, size_t len, int frame, Grid *out) {
    const uint16_t frame_count = be16(buf);
    if (!frame_count)
        return false;
    const uint32_t slot = frame >= 0 ? (uint32_t)frame % frame_count : 0u;
    if ((size_t)slot >= (len - 8u) / 8u)
        return false;
    const uint8_t *entry = buf + 8u + (size_t)slot * 8u;
    const uint32_t grid_off = be32(entry);
    const uint8_t tag = entry[4];
    if (tag > 1 || grid_off > len || len - grid_off < 8u)
        return false;
    const uint8_t *grid = buf + grid_off;
    *out = (Grid){.buf = buf,
                  .len = len,
                  .first = (size_t)grid_off + 8u,
                  .cols = be16(grid + 0),
                  .rows = be16(grid + 2),
                  .img_w = be16(grid + 4),
                  .img_h = be16(grid + 6),
                  .tag = tag};
    const bool empty = !out->cols || !out->rows;
    return !empty && out->cols <= 64 && out->rows <= 64;
}

/* True for a size that a tile or a picture may have. */
static bool picture_sized(uint32_t w, uint32_t h) {
    const bool present = w && h;
    const bool bounded = w <= (uint32_t)INST_SPRITE_MAX && h <= (uint32_t)INST_SPRITE_MAX;
    return present && bounded;
}

/* The bytes of a tile block after its two size words. */
static size_t tile_bytes(uint8_t tag, size_t area) {
    return tag ? (area >> 1U) : (area * 2U + (area >> 1U));
}

/* Checks the tile blocks of one row and gives its width and height. */
static bool measure_row(const Grid *g, size_t *pos, uint32_t *row_w, uint32_t *row_h) {
    for (uint16_t c = 0; c < g->cols; ++c) {
        if (*pos > g->len || g->len - *pos < 8u)
            return false;
        const uint32_t tw = be32(g->buf + *pos);
        const uint32_t th = be32(g->buf + *pos + 4u);
        if (!picture_sized(tw, th))
            return false;
        const size_t payload = tile_bytes(g->tag, (size_t)tw * (size_t)th);
        if (g->len - *pos - 8u < payload)
            return false;
        if (*row_w > (uint32_t)INST_SPRITE_MAX - tw)
            return false;
        *row_w += tw;
        *row_h = th;
        *pos += 8u + payload;
    }
    return true;
}

/* Pass 1: validates every tile block and measures the tiled size. */
static bool measure_grid(const Grid *g, uint32_t *tiled_w, uint32_t *tiled_h) {
    size_t pos = g->first;
    for (uint16_t r = 0; r < g->rows; ++r) {
        uint32_t row_w = 0, row_h = 0;
        if (!measure_row(g, &pos, &row_w, &row_h))
            return false;
        if (row_w > *tiled_w)
            *tiled_w = row_w;
        if (*tiled_h > (uint32_t)INST_SPRITE_MAX - row_h)
            return false;
        *tiled_h += row_h;
    }
    return picture_sized(*tiled_w, *tiled_h);
}

/* A tile of 5551 colours followed by 4 bit opacity. */
static void draw_colour_tile(const Canvas *canvas, const Tile *tile) {
    const size_t area = (size_t)tile->w * (size_t)tile->h;
    const size_t op_bytes = area >> 1U;
    const uint8_t *opacity = tile->pixels + area * 2u;
    for (uint32_t dy = 0; dy < tile->h; ++dy) {
        const uint32_t py = tile->y + dy;
        if (py >= canvas->h)
            continue;
        for (uint32_t dx = 0; dx < tile->w; ++dx) {
            const uint32_t px = tile->x + dx;
            if (px >= canvas->w)
                continue;
            const size_t p = (size_t)dy * tile->w + dx;
            const uint16_t word = be16(tile->pixels + p * 2u);
            const uint8_t r8 = (uint8_t)((((unsigned)word >> 11U) & 31U) * 255U / 31U);
            const uint8_t g8 = (uint8_t)((((unsigned)word >> 6U) & 31U) * 255U / 31U);
            const uint8_t b8 = (uint8_t)((((unsigned)word >> 1U) & 31U) * 255U / 31U);
            const unsigned ob = (p >> 1U) < op_bytes ? opacity[p >> 1U] : 0xFFU;
            const unsigned nib = (p & 1U) ? (ob & 0x0FU) : (ob >> 4U);
            uint8_t *dst = canvas->rgba + ((size_t)py * canvas->w + px) * 4u;
            dst[0] = r8;
            dst[1] = g8;
            dst[2] = b8;
            dst[3] = (uint8_t)(nib * 17u);
        }
    }
}

/* A tile of 4 bit opacity, drawn white. */
static void draw_mask_tile(const Canvas *canvas, const Tile *tile) {
    const size_t op_bytes = ((size_t)tile->w * (size_t)tile->h) >> 1U;
    for (uint32_t dy = 0; dy < tile->h; ++dy) {
        const uint32_t py = tile->y + dy;
        if (py >= canvas->h)
            continue;
        for (uint32_t dx = 0; dx < tile->w; ++dx) {
            const uint32_t px = tile->x + dx;
            if (px >= canvas->w)
                continue;
            const size_t p = (size_t)dy * tile->w + dx;
            const unsigned ob = (p >> 1U) < op_bytes ? tile->pixels[p >> 1U] : 0U;
            const unsigned nib = (p & 1U) ? (ob & 0x0FU) : (ob >> 4U);
            uint8_t *dst = canvas->rgba + ((size_t)py * canvas->w + px) * 4u;
            dst[0] = 255;
            dst[1] = 255;
            dst[2] = 255;
            dst[3] = (uint8_t)(nib * 17u);
        }
    }
}

/* Pass 2: decodes the tiles into the RGBA8888 canvas. */
static void draw_grid(const Grid *g, const Canvas *canvas) {
    size_t pos = g->first;
    uint32_t y = 0;
    for (uint16_t r = 0; r < g->rows; ++r) {
        uint32_t x = 0, last_h = 0;
        for (uint16_t c = 0; c < g->cols; ++c) {
            const Tile tile = {.pixels = g->buf + pos + 8u,
                               .x = x,
                               .y = y,
                               .w = be32(g->buf + pos),
                               .h = be32(g->buf + pos + 4u)};
            if (g->tag)
                draw_mask_tile(canvas, &tile);
            else
                draw_colour_tile(canvas, &tile);
            pos += 8u + tile_bytes(g->tag, (size_t)tile.w * (size_t)tile.h);
            x += tile.w;
            last_h = tile.h;
        }
        y += last_h;
    }
}

uint8_t *inst_sprite_decode_bundle(const uint8_t *bundle, size_t size, int frame,
                                   int *width, int *height) {
    const bool no_input = !bundle || !size;
    const bool no_output = !width || !height;
    if (no_input || no_output)
        return NULL;
    uint8_t *owned = NULL;
    size_t len = 0;
    const uint8_t *buf = inst_rnc_unpack_block(bundle, size, &owned, &len);
    if (!buf || len < 8) {
        free(owned);
        return NULL;
    }
    Grid grid = {0};
    uint32_t tiled_w = 0, tiled_h = 0;
    if (!find_grid(buf, len, frame, &grid) || !measure_grid(&grid, &tiled_w, &tiled_h)) {
        free(owned);
        return NULL;
    }
    const uint32_t out_w = (grid.img_w > 0 && grid.img_w <= tiled_w) ? grid.img_w : tiled_w;
    const uint32_t out_h = (grid.img_h > 0 && grid.img_h <= tiled_h) ? grid.img_h : tiled_h;
    uint8_t *rgba = calloc((size_t)out_w * (size_t)out_h, 4u);
    if (!rgba) {
        free(owned);
        return NULL;
    }
    const Canvas canvas = {rgba, out_w, out_h};
    draw_grid(&grid, &canvas);
    free(owned);
    *width = (int)out_w;
    *height = (int)out_h;
    return rgba;
}

/* The place of an id in the graphic set types leaf { u32 stride(4), u32 count, u32 ids[count] }, (size_t)-1 when the
 * leaf is broken or does not hold it. */
static size_t type_index(const uint8_t *raw, size_t raw_size, uint32_t resource_id) {
    uint8_t *types_owned = NULL;
    size_t types_len = 0;
    const uint8_t *types = inst_rnc_unpack_block(raw, raw_size, &types_owned, &types_len);
    if (!types || types_len < 8u) {
        free(types_owned);
        return (size_t)-1;
    }
    const uint32_t stride = be32(types);
    const uint32_t id_count = be32(types + 4u);
    if (stride != 4u || !id_count || id_count > (types_len - 8u) / 4u) {
        free(types_owned);
        return (size_t)-1;
    }
    size_t found = (size_t)-1;
    for (uint32_t i = 0; i < id_count; ++i) {
        if (be32(types + 8u + (size_t)i * 4u) == resource_id) {
            found = i;
            break;
        }
    }
    free(types_owned);
    return found;
}

/* Decodes the sprite at a place of the graphic set directory, which has room bytes before the end of the ROM. */
static uint8_t *decode_listed(const uint8_t *directory, size_t room, size_t found, int frame,
                              int *width, int *height) {
    if (room < 8u)
        return NULL;
    const uint32_t sprite_count = be32(directory);
    if (found >= sprite_count || sprite_count > 4096u ||
        (size_t)(sprite_count + 2u) * 4u > room)
        return NULL;
    const uint32_t s_start = be32(directory + 4u * (1u + found));
    const uint32_t s_end = be32(directory + 4u * (2u + found));
    if (s_start >= s_end || s_end > room)
        return NULL;
    return inst_sprite_decode_bundle(directory + s_start, s_end - s_start, frame, width, height);
}

static uint8_t *decode_from_bank(const uint8_t *rom, size_t size, size_t bank, uint32_t resource_id,
                                 int frame, int *width, int *height) {
    if (bank >= size || size - bank < (size_t)4 * 20u)
        return NULL;
    const uint32_t entry_count = be32(rom + bank);
    if (entry_count < 18u || entry_count > 512u ||
        (size_t)(entry_count + 2u) * 4u > size - bank)
        return NULL;
    const uint32_t off16 = be32(rom + bank + (size_t)4 * 17u);
    const uint32_t off16_end = be32(rom + bank + (size_t)4 * 18u);
    const uint32_t off17 = be32(rom + bank + (size_t)4 * 18u);
    const uint32_t off17_end = be32(rom + bank + (size_t)4 * 19u);
    const size_t bank_room = size - bank;
    const bool bad16 = off16 >= off16_end || off16_end > bank_room;
    const bool bad17 = off17 >= off17_end || off17_end > bank_room;
    if (bad16 || bad17)
        return NULL;

    /* Child 17: graphicsetTypes. */
    const size_t found = type_index(rom + bank + off17, off17_end - off17, resource_id);
    if (found == (size_t)-1)
        return NULL;

    /* Child 16: graphicsetDirectory (relative offsets from bank + off16). */
    const size_t dir16 = bank + off16;
    return decode_listed(rom + dir16, size - dir16, found, frame, width, height);
}

/* HUD alpha is a multiple of 17. Use 1 to mark exterior pixels once. */
static void mark_clear(uint8_t *rgba, size_t i, size_t *queue, size_t *tail, size_t capacity) {
    if (*tail < capacity && !rgba[4 * i + 3]) {
        rgba[4 * i + 3] = 1;
        queue[(*tail)++] = i;
    }
}

static bool matte_monkey(uint8_t *rgba, int w, int h) {
    const size_t stride = (size_t)w, n = stride * (size_t)h;
    size_t *queue = malloc(n * sizeof *queue);
    if (!queue)
        return false;
    size_t tail = 0;
    for (size_t i = 0; i < n; ++i) {
        const bool top_or_bottom = i < stride || i >= n - stride;
        const bool side = i % stride == 0 || i % stride == stride - 1;
        if (top_or_bottom || side)
            mark_clear(rgba, i, queue, &tail, n);
    }
    for (size_t head = 0; head < tail; ++head) {
        const size_t i = queue[head];
        if (i >= stride)
            mark_clear(rgba, i - stride, queue, &tail, n);
        if (i < n - stride)
            mark_clear(rgba, i + stride, queue, &tail, n);
        if (i % stride)
            mark_clear(rgba, i - 1, queue, &tail, n);
        if (i % stride != stride - 1)
            mark_clear(rgba, i + 1, queue, &tail, n);
    }
    free(queue);
    for (size_t i = 0; i < n; ++i) {
        uint8_t *p = rgba + 4 * i;
        if (p[3] == 1) {
            memset(p, 0, 4);
            continue;
        }
        for (int c = 0; c < 3; ++c)
            p[c] = (uint8_t)((p[c] * p[3] + 127) / 255);
        p[3] = 255;
    }
    return true;
}

uint8_t *inst_sprite_decode(const uint8_t *rom, size_t size, uint32_t resource_id, int frame,
                            int *width, int *height) {
    const bool no_input = !rom || !size;
    const bool no_output = !width || !height;
    if (no_input || no_output)
        return NULL;
    /* Audio/resource tables from DEFS.c Defs_ReadResourceWord (us-rev1/us/eu, de, eu-x). */
    static const size_t audio_tables[] = {0x28B244u, 0x28BB00u, 0x290384u};
    for (size_t i = 0; i < sizeof audio_tables / sizeof audio_tables[0]; ++i) {
        const size_t table = audio_tables[i];
        if (size < table + 28u)
            continue;
        const size_t bank = (size_t)(be32(rom + table + 24u) & 0x3FFFFFFFU);
        if (!bank || bank >= size)
            continue;
        uint8_t *pixels = decode_from_bank(rom, size, bank, resource_id, frame, width, height);
        if (!pixels)
            continue;
        if (resource_id == INST_SPRITE_FRAG_TAG_MONKEY && !matte_monkey(pixels, *width, *height)) {
            free(pixels);
            return NULL;
        }
        return pixels;
    }
    return NULL;
}
