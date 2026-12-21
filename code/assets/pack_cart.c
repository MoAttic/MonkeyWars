/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Plain cartridge reads and the RNC decoders, from the public format descriptions.
 *
 * RNC method 1: the stream is a little-endian bit stream, least significant bit first, read in 16-bit words on
 * demand, with raw literal bytes taken from the byte position of the next unread word. A chunk is three Huffman
 * tables (literal run length, match distance, match length), a 16-bit count of literal/match pairs, then a
 * literal run, then (match, literal run) pairs. Code lengths are 4 bits, assigned canonically by (length, symbol
 * index), bit-reversed; symbols from 2 up carry symbol-1 extra bits.
 *
 * RNC method 2: an LZ77 stream without Huffman tables. Flag bits are read most significant bit first from whole
 * bytes. After two unused bits: 0 is a literal byte, 10 starts a match of 4+x bytes (or 6..8 with the extension,
 * extension value 9 being a raw run), 110 is a 2-byte match, 1110 a 3-byte match, 1111 a match of byte+8 bytes
 * where byte 0 ends a chunk. The header's two CRC-16s are checked on both sides.
 */
#include "pack_cart.h"

#include <pthread.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the cartridge image ---- */

static struct {
    FILE *file;
    size_t size;
    pthread_mutex_t lock;
} cart = {.lock = PTHREAD_MUTEX_INITIALIZER};

/**
 * Closes the file under the lock the caller already holds.
 */
static void cart_release(void)
{
    if (cart.file) fclose(cart.file);
    cart.file = nullptr;
    cart.size = 0;
}

int Pack_CartOpen(const MoTechVfs *vfs)
{
    if (!vfs) return MOTECH_ERR_INVALID;
    char path[4096];
    const int found = motech_vfs_resolve(vfs, PACK_CART_FILE, path, sizeof path, nullptr);
    if (found != MOTECH_OK) return found;
    FILE *file = fopen(path, "rb");
    if (!file) return MOTECH_ERR_IO;
    if (fseek(file, 0, SEEK_END)) {
        fclose(file);
        return MOTECH_ERR_IO;
    }
    const long end = ftell(file);
    if (end < 0) {
        fclose(file);
        return MOTECH_ERR_IO;
    }
    if (end == 0 || (unsigned long)end > PACK_CART_MAX_BYTES) {
        fclose(file);
        return MOTECH_ERR_FORMAT;
    }
    pthread_mutex_lock(&cart.lock);
    cart_release();
    cart.file = file;
    cart.size = (size_t)end;
    pthread_mutex_unlock(&cart.lock);
    return MOTECH_OK;
}

void Pack_CartClose(void)
{
    pthread_mutex_lock(&cart.lock);
    cart_release();
    pthread_mutex_unlock(&cart.lock);
}

size_t Pack_CartSize(void)
{
    pthread_mutex_lock(&cart.lock);
    const size_t size = cart.size;
    pthread_mutex_unlock(&cart.lock);
    return size;
}

int Pack_CartRead(uint32_t offset, void *out, size_t bytes)
{
    if (!out && bytes) return MOTECH_ERR_INVALID;
    pthread_mutex_lock(&cart.lock);
    int status = MOTECH_OK;
    if (!cart.file)
        status = MOTECH_ERR_NOT_FOUND;
    else if (offset > cart.size || bytes > cart.size - offset)
        status = MOTECH_ERR_FORMAT;
    else if (bytes && (fseek(cart.file, (long)offset, SEEK_SET) || fread(out, 1, bytes, cart.file) != bytes))
        status = MOTECH_ERR_IO;
    pthread_mutex_unlock(&cart.lock);
    return status;
}

/**
 * Reads the big-endian word at a place.
 * @param p Four readable bytes.
 * @return The word.
 */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

int Pack_CartReadStream(uint32_t offset, uint8_t **out, size_t *size)
{
    if (!out || !size) return MOTECH_ERR_INVALID;
    *out = nullptr;
    *size = 0;
    uint8_t header[PACK_RNC_HEADER_BYTES];
    int status = Pack_CartRead(offset, header, sizeof header);
    if (status != MOTECH_OK) return status;
    if (header[0] != 'R' || header[1] != 'N' || header[2] != 'C' || (header[3] != 1 && header[3] != 2))
        return MOTECH_ERR_FORMAT;
    const uint32_t unpacked = be32(header + 4), packed = be32(header + 8);
    if (unpacked > PACK_RNC_MAX_UNPACKED || packed > PACK_CART_MAX_BYTES) return MOTECH_ERR_FORMAT;
    uint8_t *stream = malloc((size_t)PACK_RNC_HEADER_BYTES + packed);
    uint8_t *data = malloc(unpacked ? unpacked : 1);
    if (!stream || !data) {
        free(stream);
        free(data);
        return MOTECH_ERR_NOMEM;
    }
    status = Pack_CartRead(offset, stream, (size_t)PACK_RNC_HEADER_BYTES + packed);
    if (status == MOTECH_OK) status = Pack_RncUnpack(stream, (size_t)PACK_RNC_HEADER_BYTES + packed, data, unpacked);
    free(stream);
    if (status != MOTECH_OK) {
        free(data);
        return status;
    }
    *out = data;
    *size = unpacked;
    return MOTECH_OK;
}

/* ---- RNC ---- */

typedef struct {
    uint16_t mask, code;
    uint8_t bits, symbol;
} Leaf;

typedef struct {
    Leaf leaf[16];
    int count;
} Table;

/*
 * The method 1 decoder prefetches one 16-bit word beyond the last bit it consumes, so it may look up to two bytes
 * past the counted packed size. [p, end) is the readable window including that look-ahead, the bytes of it at or
 * beyond data_end are not input and read as zero.
 */
typedef struct {
    const uint8_t *p, *end, *data_end;
    uint32_t buf;
    int cnt;
    jmp_buf *fail;
} Bits;

/**
 * Leaves the decoder for the status path of the caller.
 * @param fail The caller's jump target.
 */
[[noreturn]] static void corrupt(jmp_buf *fail)
{
    longjmp(*fail, 1);
}

/**
 * Reads one input byte, zero beyond the counted packed bytes.
 * @param b The method 1 reader.
 * @param at Place of the byte.
 * @return The byte.
 */
static uint32_t input_byte(const Bits *b, const uint8_t *at)
{
    return at < b->data_end ? *at : 0u;
}

/**
 * Reads the next 16-bit little-endian word without consuming it.
 * @param b The method 1 reader.
 * @return The word, zero when less than two bytes remain.
 */
static uint32_t word(const Bits *b)
{
    return b->p + 2 <= b->end ? input_byte(b, b->p) | input_byte(b, b->p + 1) << 8 : 0u;
}

/**
 * Takes n bits from the method 1 stream.
 * @param b The reader.
 * @param n Bit count, at most 16.
 * @return The bits, least significant first.
 */
static uint32_t get(Bits *b, int n)
{
    while (b->cnt < n) {
        if (b->p + 2 > b->end) corrupt(b->fail);
        b->buf |= word(b) << b->cnt;
        b->p += 2;
        b->cnt += 16;
    }
    const uint32_t v = b->buf & ((1u << n) - 1);
    b->buf >>= n;
    b->cnt -= n;
    return v;
}

/**
 * Looks at the next 16 bits without consuming them.
 * @param b The reader.
 * @return The bits.
 */
static uint32_t peek16(const Bits *b)
{
    return (b->buf | (word(b) << b->cnt)) & 0xFFFFu;
}

/**
 * Reads one Huffman table.
 * @param b The reader.
 * @param t Receives the table.
 */
static void read_table(Bits *b, Table *t)
{
    uint8_t len[32];
    uint32_t n = get(b, 5), next = 0, step = 0x80000000u;
    memset(t, 0, sizeof *t);
    if (n > 32) corrupt(b->fail);
    for (uint32_t i = 0; i < n; i++) len[i] = (uint8_t)get(b, 4);
    for (int bits = 1; bits <= 15; bits++, step >>= 1)
        for (uint32_t i = 0; i < n; i++) {
            if (len[i] != bits) continue;
            if (t->count == 16) corrupt(b->fail);
            uint32_t rev = 0;
            for (int k = 0; k < bits; k++)
                if (next & (0x80000000u >> k)) rev |= 1u << k;
            t->leaf[t->count++] = (Leaf){(uint16_t)((1u << bits) - 1), (uint16_t)rev, (uint8_t)bits, (uint8_t)i};
            next += step;
        }
}

/**
 * Decodes one symbol and its extra bits.
 * @param b The reader.
 * @param t The table of the symbol.
 * @return The decoded value.
 */
static uint32_t symbol(Bits *b, const Table *t)
{
    const uint32_t w = peek16(b);
    int i = 0;
    while (i < t->count && (w & t->leaf[i].mask) != t->leaf[i].code) i++;
    if (i == t->count) corrupt(b->fail);
    get(b, t->leaf[i].bits);
    uint32_t v = t->leaf[i].symbol;
    if (v >= 2) v = (1u << (v - 1)) | get(b, (int)v - 1);
    return v;
}

/**
 * Unpacks a method 1 stream. A corrupt stream leaves through the jump target of the reader.
 * @param fail The caller's jump target.
 * @param src The packed bytes after the header.
 * @param dst Receives the unpacked bytes.
 * @param packed Packed byte count.
 * @param unpacked Unpacked byte count.
 */
static void rnc1_body(jmp_buf *fail, const uint8_t *src, uint8_t *dst, uint32_t packed, uint32_t unpacked)
{
    Bits b = {src, src + packed + 2, src + packed, 0, 0, fail};
    uint8_t *out = dst, *const out_end = out + unpacked;
    Table t[3];
    get(&b, 2); /* lock and key flags */
    do {
        read_table(&b, &t[0]);
        read_table(&b, &t[1]);
        read_table(&b, &t[2]);
        uint32_t runs = (get(&b, 16) - 1) & 0xFFFFu;
        for (;;) {
            const uint32_t n = symbol(&b, &t[0]);
            if (n > (uint32_t)(out_end - out) || n > (uint32_t)(b.end - b.p)) corrupt(fail);
            for (uint32_t i = 0; i < n; i++) out[i] = (uint8_t)input_byte(&b, b.p + i);
            out += n;
            b.p += n;
            if (!runs--) break;
            const uint32_t dist = symbol(&b, &t[1]) + 1;
            uint32_t len = symbol(&b, &t[2]) + 2;
            if (dist > (uint32_t)(out - dst) || len > (uint32_t)(out_end - out)) corrupt(fail);
            for (; len; len--, out++) *out = out[-(ptrdiff_t)dist];
        }
    } while (out < out_end && b.p < b.end - 2);
    if (out != out_end) corrupt(fail);
}

typedef struct {
    const uint8_t *p, *end;
    uint32_t buf;
    int cnt;
    jmp_buf *fail;
} Bits2;

/**
 * Takes one byte of the method 2 stream.
 * @param b The reader.
 * @return The byte.
 */
static uint32_t byte2(Bits2 *b)
{
    if (b->p >= b->end) corrupt(b->fail);
    return *b->p++;
}

/**
 * Takes one flag bit of the method 2 stream, most significant bit first.
 * @param b The reader.
 * @return The bit.
 */
static uint32_t bit2(Bits2 *b)
{
    if (!b->cnt) {
        b->buf = byte2(b);
        b->cnt = 8;
    }
    b->cnt--;
    return (b->buf >> b->cnt) & 1u;
}

/**
 * Reads a method 2 match distance.
 * @param b The reader.
 * @return The distance, at least 1.
 */
static uint32_t distance2(Bits2 *b)
{
    uint32_t high = 0;
    if (bit2(b)) {
        high = bit2(b);
        if (bit2(b)) {
            high = high * 2 + 4 + bit2(b);
            if (!bit2(b)) high = high * 2 + bit2(b);
        } else if (!high) {
            high = bit2(b) + 2;
        }
    }
    return (high << 8) + byte2(b) + 1;
}

uint16_t Pack_RncCrc16(const void *data, size_t size)
{
    const uint8_t *p = data;
    uint32_t crc = 0;
    while (size--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++) crc = crc & 1u ? (crc >> 1) ^ 0xA001u : crc >> 1;
    }
    return (uint16_t)crc;
}

/**
 * Reads a big-endian field of the header.
 * @param p First byte.
 * @param n Width in bytes, at most 4.
 * @return The value.
 */
static uint32_t be(const uint8_t *p, int n)
{
    uint32_t v = 0;
    while (n--) v = v << 8 | *p++;
    return v;
}

/**
 * Unpacks a method 2 stream. A corrupt stream leaves through the jump target.
 * @param fail The caller's jump target.
 * @param h The 18 byte header, the packed bytes follow it.
 * @param dst Receives the unpacked bytes.
 * @param packed Packed byte count.
 * @param unpacked Unpacked byte count.
 */
static void rnc2_body(jmp_buf *fail, const uint8_t *h, uint8_t *dst, uint32_t packed, uint32_t unpacked)
{
    const uint8_t *d = h + PACK_RNC_HEADER_BYTES;
    Bits2 b = {d, d + packed, 0, 0, fail};
    uint8_t *out = dst, *const out_end = out + unpacked;
    uint32_t len, dist;
    bit2(&b); /* lock and key flags */
    bit2(&b);
    while (out < out_end) {
        if (!bit2(&b)) {
            *out++ = (uint8_t)byte2(&b);
            continue;
        }
        if (!bit2(&b)) {
            len = 4 + bit2(&b);
            if (bit2(&b)) {
                len = (len - 1) * 2 + bit2(&b);
                if (len == 9) {
                    len = 0;
                    for (int i = 0; i < 4; i++) len = len * 2 + bit2(&b);
                    for (len = (len + 3) * 4; len; len--) {
                        if (out == out_end) corrupt(fail);
                        *out++ = (uint8_t)byte2(&b);
                    }
                    continue;
                }
            }
            dist = distance2(&b);
        } else if (bit2(&b)) {
            if (bit2(&b)) {
                len = byte2(&b) + 8;
                if (len == 8) {
                    if (!bit2(&b)) break; /* last chunk */
                    continue;
                }
            } else {
                len = 3;
            }
            dist = distance2(&b);
        } else {
            len = 2;
            dist = byte2(&b) + 1;
        }
        if (dist > (uint32_t)(out - dst) || len > (uint32_t)(out_end - out)) corrupt(fail);
        for (; len; len--, out++) *out = out[-(ptrdiff_t)dist];
    }
    if (out != out_end) corrupt(fail);
}

/**
 * Runs the decoder of the stream's method and returns instead of leaving on a corrupt stream.
 * @param h The whole stream, header first.
 * @param dst Receives the unpacked bytes.
 * @param packed Packed byte count of the header.
 * @param unpacked Unpacked byte count of the header.
 * @return MOTECH_OK or MOTECH_ERR_FORMAT.
 */
[[gnu::noinline]] static int rnc_run(const uint8_t *h, void *dst, uint32_t packed, uint32_t unpacked)
{
    jmp_buf fail;
    if (setjmp(fail)) return MOTECH_ERR_FORMAT;
    if (h[3] == 1)
        rnc1_body(&fail, h + PACK_RNC_HEADER_BYTES, dst, packed, unpacked);
    else
        rnc2_body(&fail, h, dst, packed, unpacked);
    return MOTECH_OK;
}

int Pack_RncUnpack(const void *stream, size_t length, void *dst, uint32_t unpacked_size)
{
    const uint8_t *h = stream;
    if (!h || !dst) return MOTECH_ERR_INVALID;
    if (length < PACK_RNC_HEADER_BYTES || h[0] != 'R' || h[1] != 'N' || h[2] != 'C' || (h[3] != 1 && h[3] != 2))
        return MOTECH_ERR_FORMAT;
    const uint32_t unpacked = be(h + 4, 4), packed = be(h + 8, 4);
    if (unpacked != unpacked_size || unpacked > 0x7FFFFFFFu || packed > 0x7FFFFFFFu ||
        packed > length - PACK_RNC_HEADER_BYTES)
        return MOTECH_ERR_FORMAT;
    if (Pack_RncCrc16(h + PACK_RNC_HEADER_BYTES, packed) != be(h + 14, 2)) return MOTECH_ERR_FORMAT;
    const int status = rnc_run(h, dst, packed, unpacked);
    if (status != MOTECH_OK) return status;
    return Pack_RncCrc16(dst, unpacked) == be(h + 12, 2) ? MOTECH_OK : MOTECH_ERR_FORMAT;
}
