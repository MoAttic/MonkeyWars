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

static bool rnc1_unpack(const uint8_t *src, size_t packed_size, uint8_t *dst, size_t unpacked_size) {
    Rnc1Bits b = {src, src + packed_size + 2, src + packed_size, 0, 0};
    uint8_t *out = dst, *const out_end = dst + unpacked_size;
    Rnc1Table t[3];
    uint32_t flags = 0;
    if (!rnc1_get(&b, 2, &flags))
        return false;
    do {
        uint32_t raw_runs = 0;
        if (!rnc1_read_table(&b, &t[0]) || !rnc1_read_table(&b, &t[1]) ||
            !rnc1_read_table(&b, &t[2]) || !rnc1_get(&b, 16, &raw_runs))
            return false;
        uint32_t runs = (raw_runs - 1U) & 0xFFFFU;
        for (;;) {
            uint32_t lit = 0;
            if (!rnc1_symbol(&b, &t[0], &lit))
                return false;
            if (lit > (size_t)(out_end - out) || lit > (size_t)(b.end - b.p))
                return false;
            for (uint32_t i = 0; i < lit; ++i)
                out[i] = (uint8_t)rnc1_byte(&b, b.p + i);
            out += lit;
            b.p += lit;
            if (!runs--)
                break;
            uint32_t dist_s = 0, len_s = 0;
            if (!rnc1_symbol(&b, &t[1], &dist_s) || !rnc1_symbol(&b, &t[2], &len_s))
                return false;
            const uint32_t dist = dist_s + 1u, len = len_s + 2u;
            if (dist > (size_t)(out - dst) || len > (size_t)(out_end - out))
                return false;
            for (uint32_t k = 0; k < len; ++k, ++out)
                *out = out[-(ptrdiff_t)dist];
        }
    } while (out < out_end && b.p < b.end - 2);
    return out == out_end;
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

static bool rnc2_unpack(const uint8_t *data, size_t packed_size, uint8_t *dst, size_t unpacked_size) {
    Rnc2Bits b = {data, data + packed_size, 0, 0};
    uint8_t *out = dst, *const out_end = dst + unpacked_size;
    uint32_t bit = 0;
    if (!rnc2_bit(&b, &bit) || !rnc2_bit(&b, &bit))
        return false;
    while (out < out_end) {
        if (!rnc2_bit(&b, &bit))
            return false;
        if (!bit) {
            uint32_t v = 0;
            if (!rnc2_byte(&b, &v))
                return false;
            *out++ = (uint8_t)v;
            continue;
        }
        uint32_t len = 0, dist = 0;
        if (!rnc2_bit(&b, &bit))
            return false;
        if (!bit) {
            uint32_t b1 = 0, b2 = 0;
            if (!rnc2_bit(&b, &b1) || !rnc2_bit(&b, &b2))
                return false;
            len = 4u + b1;
            if (b2) {
                uint32_t b3 = 0;
                if (!rnc2_bit(&b, &b3))
                    return false;
                len = (len - 1u) * 2u + b3;
                if (len == 9u) {
                    len = 0;
                    for (int i = 0; i < 4; ++i) {
                        uint32_t nb = 0;
                        if (!rnc2_bit(&b, &nb))
                            return false;
                        len = len * 2u + nb;
                    }
                    for (len = (len + 3u) * 4u; len; --len) {
                        uint32_t v = 0;
                        if (out == out_end || !rnc2_byte(&b, &v))
                            return false;
                        *out++ = (uint8_t)v;
                    }
                    continue;
                }
            }
            if (!rnc2_distance(&b, &dist))
                return false;
        } else {
            if (!rnc2_bit(&b, &bit))
                return false;
            if (bit) {
                if (!rnc2_bit(&b, &bit))
                    return false;
                if (bit) {
                    uint32_t extra = 0;
                    if (!rnc2_byte(&b, &extra))
                        return false;
                    len = extra + 8u;
                    if (len == 8u) {
                        if (!rnc2_bit(&b, &bit))
                            return false;
                        if (!bit)
                            break;
                        continue;
                    }
                } else {
                    len = 3u;
                }
                if (!rnc2_distance(&b, &dist))
                    return false;
            } else {
                uint32_t d = 0;
                if (!rnc2_byte(&b, &d))
                    return false;
                len = 2u;
                dist = d + 1u;
            }
        }
        if (dist > (size_t)(out - dst) || len > (size_t)(out_end - out))
            return false;
        for (uint32_t k = 0; k < len; ++k, ++out)
            *out = out[-(ptrdiff_t)dist];
    }
    return out == out_end;
}

const uint8_t *inst_rnc_unpack_block(const uint8_t *raw, size_t raw_size, uint8_t **allocated,
                                     size_t *out_size) {
    *allocated = NULL;
    if (raw_size >= RNC_HEADER_BYTES && raw[0] == 'R' && raw[1] == 'N' && raw[2] == 'C' &&
        (raw[3] == 1 || raw[3] == 2)) {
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

uint8_t *inst_sprite_decode_bundle(const uint8_t *bundle, size_t size, int frame,
                                   int *width, int *height) {
    if (!bundle || !size || !width || !height)
        return NULL;
    uint8_t *owned = NULL;
    size_t len = 0;
    const uint8_t *buf = inst_rnc_unpack_block(bundle, size, &owned, &len);
    if (!buf || len < 8) {
        free(owned);
        return NULL;
    }
    const uint16_t frame_count = be16(buf);
    if (!frame_count) {
        free(owned);
        return NULL;
    }
    const uint32_t slot = frame >= 0 ? (uint32_t)frame % frame_count : 0u;
    if ((size_t)slot >= (len - 8u) / 8u) {
        free(owned);
        return NULL;
    }
    const uint8_t *entry = buf + 8u + (size_t)slot * 8u;
    const uint32_t grid_off = be32(entry);
    const uint8_t tag = entry[4];
    if (tag > 1 || grid_off > len || len - grid_off < 8u) {
        free(owned);
        return NULL;
    }
    const uint8_t *grid = buf + grid_off;
    const uint16_t cols = be16(grid + 0);
    const uint16_t rows = be16(grid + 2);
    const uint16_t img_w = be16(grid + 4);
    const uint16_t img_h = be16(grid + 6);
    if (!cols || !rows || cols > 64 || rows > 64) {
        free(owned);
        return NULL;
    }

    /* Pass 1: validate every tile block and measure total tiled dimensions. */
    size_t pos = (size_t)grid_off + 8u;
    uint32_t tiled_w = 0, tiled_h = 0;
    for (uint16_t r = 0; r < rows; ++r) {
        uint32_t row_w = 0, row_h = 0;
        for (uint16_t c = 0; c < cols; ++c) {
            if (pos > len || len - pos < 8u) {
                free(owned);
                return NULL;
            }
            const uint32_t tw = be32(buf + pos);
            const uint32_t th = be32(buf + pos + 4u);
            if (!tw || !th || tw > (uint32_t)INST_SPRITE_MAX || th > (uint32_t)INST_SPRITE_MAX) {
                free(owned);
                return NULL;
            }
            const size_t area = (size_t)tw * (size_t)th;
            const size_t payload = tag ? (area >> 1U) : (area * 2U + (area >> 1U));
            if (len - pos - 8u < payload) {
                free(owned);
                return NULL;
            }
            if (row_w > (uint32_t)INST_SPRITE_MAX - tw) {
                free(owned);
                return NULL;
            }
            row_w += tw;
            row_h = th;
            pos += 8u + payload;
        }
        if (row_w > tiled_w)
            tiled_w = row_w;
        if (tiled_h > (uint32_t)INST_SPRITE_MAX - row_h) {
            free(owned);
            return NULL;
        }
        tiled_h += row_h;
    }
    if (!tiled_w || !tiled_h || tiled_w > (uint32_t)INST_SPRITE_MAX ||
        tiled_h > (uint32_t)INST_SPRITE_MAX) {
        free(owned);
        return NULL;
    }
    const uint32_t out_w = (img_w > 0 && img_w <= tiled_w) ? img_w : tiled_w;
    const uint32_t out_h = (img_h > 0 && img_h <= tiled_h) ? img_h : tiled_h;
    uint8_t *rgba = calloc((size_t)out_w * (size_t)out_h, 4u);
    if (!rgba) {
        free(owned);
        return NULL;
    }

    /* Pass 2: decode tiles into RGBA8888 canvas. */
    pos = (size_t)grid_off + 8u;
    uint32_t y = 0;
    for (uint16_t r = 0; r < rows; ++r) {
        uint32_t x = 0, last_h = 0;
        for (uint16_t c = 0; c < cols; ++c) {
            const uint32_t tw = be32(buf + pos);
            const uint32_t th = be32(buf + pos + 4u);
            const size_t area = (size_t)tw * (size_t)th;
            const size_t op_bytes = area >> 1U;
            const uint8_t *pixels = buf + pos + 8u;
            if (!tag) {
                const uint8_t *opacity = pixels + area * 2u;
                for (uint32_t dy = 0; dy < th; ++dy) {
                    const uint32_t py = y + dy;
                    if (py >= out_h)
                        continue;
                    for (uint32_t dx = 0; dx < tw; ++dx) {
                        const uint32_t px = x + dx;
                        if (px >= out_w)
                            continue;
                        const size_t p = (size_t)dy * tw + dx;
                        const uint16_t word = be16(pixels + p * 2u);
                        const uint8_t r8 = (uint8_t)((((unsigned)word >> 11U) & 31U) * 255U / 31U);
                        const uint8_t g8 = (uint8_t)((((unsigned)word >> 6U) & 31U) * 255U / 31U);
                        const uint8_t b8 = (uint8_t)((((unsigned)word >> 1U) & 31U) * 255U / 31U);
                        const unsigned ob = (p >> 1U) < op_bytes ? opacity[p >> 1U] : 0xFFU;
                        const unsigned nib = (p & 1U) ? (ob & 0x0FU) : (ob >> 4U);
                        uint8_t *dst = rgba + ((size_t)py * out_w + px) * 4u;
                        dst[0] = r8;
                        dst[1] = g8;
                        dst[2] = b8;
                        dst[3] = (uint8_t)(nib * 17u);
                    }
                }
                pos += 8u + area * 2u + op_bytes;
            } else {
                for (uint32_t dy = 0; dy < th; ++dy) {
                    const uint32_t py = y + dy;
                    if (py >= out_h)
                        continue;
                    for (uint32_t dx = 0; dx < tw; ++dx) {
                        const uint32_t px = x + dx;
                        if (px >= out_w)
                            continue;
                        const size_t p = (size_t)dy * tw + dx;
                        const unsigned ob = (p >> 1U) < op_bytes ? pixels[p >> 1U] : 0U;
                        const unsigned nib = (p & 1U) ? (ob & 0x0FU) : (ob >> 4U);
                        uint8_t *dst = rgba + ((size_t)py * out_w + px) * 4u;
                        dst[0] = 255;
                        dst[1] = 255;
                        dst[2] = 255;
                        dst[3] = (uint8_t)(nib * 17u);
                    }
                }
                pos += 8u + op_bytes;
            }
            x += tw;
            last_h = th;
        }
        y += last_h;
    }
    free(owned);
    *width = (int)out_w;
    *height = (int)out_h;
    return rgba;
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
    if (off16 >= off16_end || off16_end > bank_room || off17 >= off17_end || off17_end > bank_room)
        return NULL;

    /* Child 17: graphicsetTypes leaf { u32 stride(4), u32 count, u32 ids[count] }. */
    uint8_t *types_owned = NULL;
    size_t types_len = 0;
    const uint8_t *types = inst_rnc_unpack_block(rom + bank + off17, off17_end - off17, &types_owned, &types_len);
    if (!types || types_len < 8u) {
        free(types_owned);
        return NULL;
    }
    const uint32_t stride = be32(types);
    const uint32_t id_count = be32(types + 4u);
    if (stride != 4u || !id_count || id_count > (types_len - 8u) / 4u) {
        free(types_owned);
        return NULL;
    }
    size_t found = (size_t)-1;
    for (uint32_t i = 0; i < id_count; ++i) {
        if (be32(types + 8u + (size_t)i * 4u) == resource_id) {
            found = i;
            break;
        }
    }
    free(types_owned);
    if (found == (size_t)-1)
        return NULL;

    /* Child 16: graphicsetDirectory (relative offsets from bank + off16). */
    const size_t dir16 = bank + off16;
    const size_t dir16_room = size - dir16;
    if (dir16_room < 8u)
        return NULL;
    const uint32_t sprite_count = be32(rom + dir16);
    if (found >= sprite_count || sprite_count > 4096u ||
        (size_t)(sprite_count + 2u) * 4u > dir16_room)
        return NULL;
    const uint32_t s_start = be32(rom + dir16 + 4u * (1u + found));
    const uint32_t s_end = be32(rom + dir16 + 4u * (2u + found));
    if (s_start >= s_end || s_end > dir16_room)
        return NULL;
    return inst_sprite_decode_bundle(rom + dir16 + s_start, s_end - s_start, frame, width, height);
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
    for (size_t i = 0; i < n; ++i)
        if (i < stride || i >= n - stride || i % stride == 0 || i % stride == stride - 1)
            mark_clear(rgba, i, queue, &tail, n);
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
    if (!rom || !size || !width || !height)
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
