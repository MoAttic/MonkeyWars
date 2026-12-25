/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The zip writer and reader of inst_zip.h: archive bytes, stored and deflate entries, refusals and
 * damage. */
#include "det.h"
#include "packaging/native/inst_zip.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BIG 5000u

typedef struct {
    const char *name;
    const uint8_t *data;
    size_t size;
} Entry;

/* One entry of an archive laid by hand, so methods and damage the writer cannot make are covered.
 */
typedef struct {
    const char *name;
    const uint8_t *packed;
    size_t packed_size;
    uint32_t size, crc;
    unsigned method, flags;
} Raw;

static size_t build(uint8_t *out, const Raw *entries, size_t count, const char *comment) {
    size_t at = 0;
    uint32_t offset[16] = {0};
    CHECK(count <= 16);
    for (size_t i = 0; i < count; ++i) {
        const Raw *e = &entries[i];
        const size_t name = strlen(e->name);
        offset[i] = (uint32_t)at;
        memset(out + at, 0, 30);
        det_le32(out + at, 0x04034b50u);
        det_le16(out + at + 8, e->method);
        det_le16(out + at + 26, (unsigned)name);
        for (size_t c = 0; c < name; ++c)
            out[at + 30 + c] = (uint8_t)e->name[c];
        if (e->packed_size)
            memcpy(out + at + 30 + name, e->packed, e->packed_size);
        at += 30 + name + e->packed_size;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const Raw *e = &entries[i];
        const size_t name = strlen(e->name);
        memset(out + at, 0, 46);
        det_le32(out + at, 0x02014b50u);
        det_le16(out + at + 8, e->flags);
        det_le16(out + at + 10, e->method);
        det_le32(out + at + 16, e->crc);
        det_le32(out + at + 20, (uint32_t)e->packed_size);
        det_le32(out + at + 24, e->size);
        det_le16(out + at + 28, (unsigned)name);
        det_le32(out + at + 42, offset[i]);
        for (size_t c = 0; c < name; ++c)
            out[at + 46 + c] = (uint8_t)e->name[c];
        at += 46 + name;
    }
    const size_t note = strlen(comment);
    memset(out + at, 0, 22);
    det_le32(out + at, 0x06054b50u);
    det_le16(out + at + 8, (unsigned)count);
    det_le16(out + at + 10, (unsigned)count);
    det_le32(out + at + 12, (uint32_t)(at - directory));
    det_le32(out + at + 16, (uint32_t)directory);
    det_le16(out + at + 20, (unsigned)note);
    for (size_t c = 0; c < note; ++c)
        out[at + 22 + c] = (uint8_t)comment[c];
    return at + 22 + note;
}

static InstZip *open_bytes(const uint8_t *bytes, size_t size) {
    const char *path = det_path("case.zip");
    det_write_file(path, bytes, size);
    char error[160] = "";
    det_poison_stack();
    InstZip *zip = inst_zip_open(path, error, sizeof error);
    CHECK(zip != NULL || error[0] != '\0');
    return zip;
}

static void expect_entry(InstZip *zip, size_t index, const Entry *want) {
    char error[160] = "";
    size_t size = 99;
    CHECK(strcmp(inst_zip_name(zip, index), want->name) == 0);
    uint8_t *got = inst_zip_extract(zip, index, BIG, &size, error, sizeof error);
    CHECK(got != NULL && size == want->size && got[size] == 0);
    CHECK(!size || memcmp(got, want->data, size) == 0);
    det_note(want->name, got, size);
    free(got);
}

static void expect_refused(InstZip *zip, size_t index, size_t maximum) {
    char error[160] = "";
    size_t size = 99;
    CHECK(inst_zip_extract(zip, index, maximum, &size, error, sizeof error) == NULL);
    CHECK(size == 0 && error[0] != '\0');
    det_note_text("refused", error);
}

static uint8_t *write_archive(const char *leaf, const Entry *entries, size_t count, size_t *size) {
    const char *path = det_path(leaf);
    char error[160] = "";
    det_poison_stack();
    InstZipWriter *writer = inst_zip_writer_create(path, error, sizeof error);
    CHECK(writer != NULL);
    for (size_t i = 0; i < count; ++i)
        CHECK(inst_zip_writer_add(writer, entries[i].name, entries[i].data, entries[i].size) == 0);
    CHECK(inst_zip_writer_count(writer) == count);
    CHECK(inst_zip_writer_finish(writer, error, sizeof error) == 0);
    uint8_t *bytes = det_read_file(path, size);
    CHECK(bytes != NULL);
    return bytes;
}

static void writer_archives(const uint8_t *pattern) {
    const Entry entries[] = {{"image.bin", pattern, BIG},
                             {"dir/nested/deeper/text.txt", (const uint8_t *)"nested\n", 7},
                             {"empty", NULL, 0},
                             {"caf\xc3\xa9.txt", pattern + 3, 13}};
    const size_t count = sizeof entries / sizeof entries[0];
    size_t size = 0, again_size = 0;
    uint8_t *bytes = write_archive("a.pk3", entries, count, &size);
    uint8_t *again = write_archive("b.pk3", entries, count, &again_size);
    CHECK(size == again_size && memcmp(bytes, again, size) == 0);
    det_note("writer-archive", bytes, size);
    /* every payload starts on an 8 byte boundary */
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        CHECK(at + 30 <= size && memcmp(bytes + at, "PK\3\4", 4) == 0);
        const size_t name = (size_t)bytes[at + 26] | (size_t)bytes[at + 27] << 8u;
        const size_t extra = (size_t)bytes[at + 28] | (size_t)bytes[at + 29] << 8u;
        const size_t payload = at + 30 + name + extra;
        CHECK(payload % 8 == 0);
        at = payload + entries[i].size;
    }
    InstZip *zip = inst_zip_open(det_path("a.pk3"), NULL, 0);
    CHECK(zip != NULL && inst_zip_count(zip) == count);
    for (size_t i = 0; i < count; ++i) {
        CHECK(!inst_zip_is_directory(zip, i));
        expect_entry(zip, i, &entries[i]);
    }
    expect_refused(zip, 0, BIG - 1);
    inst_zip_close(zip);
    free(bytes);
    free(again);
}

static void writer_refusals(void) {
    const char *const bad[] = {"",      "/abs",   "back\\slash", "trailing/", "..",
                               "../up", "a/../b", "./a",         "a//b"};
    const char *path = det_path("refused.pk3");
    char error[160] = "";
    InstZipWriter *writer = inst_zip_writer_create(path, error, sizeof error);
    CHECK(writer != NULL);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        errno = 0;
        CHECK(inst_zip_writer_add(writer, bad[i], "x", 1) == -1 && errno == EINVAL);
    }
    CHECK(inst_zip_writer_add(writer, NULL, "x", 1) == -1);
    CHECK(inst_zip_writer_add(writer, "no-data", NULL, 1) == -1);
    CHECK(inst_zip_writer_add(writer, "once", "x", 1) == 0);
    errno = 0;
    CHECK(inst_zip_writer_add(writer, "once", "y", 1) == -1 && errno == EEXIST);
    CHECK(inst_zip_writer_count(writer) == 1);
    inst_zip_writer_abort(writer);
    CHECK(!det_exists(path));
    inst_zip_writer_abort(NULL);
    CHECK(inst_zip_writer_count(NULL) == 0);
    CHECK(inst_zip_writer_add(NULL, "a", "x", 1) == -1);
    CHECK(inst_zip_writer_finish(NULL, error, sizeof error) == -1);
    CHECK(inst_zip_writer_create("", error, sizeof error) == NULL);
    CHECK(inst_zip_writer_create(det_path("no/such/dir.pk3"), error, sizeof error) == NULL);
    CHECK(inst_zip_open(det_path("absent.zip"), error, sizeof error) == NULL);
    inst_zip_close(NULL);
}

/* Enough entries to grow the writer's name table and entry list. */
static void writer_many(void) {
    char error[160] = "";
    InstZipWriter *writer = inst_zip_writer_create(det_path("many.pk3"), error, sizeof error);
    CHECK(writer != NULL);
    for (unsigned i = 0; i < 800; ++i) {
        char name[32];
        CHECK(snprintf(name, sizeof name, "many/%03u", i) > 0);
        CHECK(inst_zip_writer_add(writer, name, name, strlen(name)) == 0);
    }
    CHECK(inst_zip_writer_add(writer, "many/000", "x", 1) == -1);
    CHECK(inst_zip_writer_finish(writer, error, sizeof error) == 0);
    size_t size = 0;
    uint8_t *bytes = det_read_file(det_path("many.pk3"), &size);
    CHECK(bytes != NULL);
    det_note("many-archive", bytes, size);
    free(bytes);
    InstZip *zip = inst_zip_open(det_path("many.pk3"), error, sizeof error);
    CHECK(zip != NULL && inst_zip_count(zip) == 800);
    CHECK(strcmp(inst_zip_name(zip, 799), "many/799") == 0);
    inst_zip_close(zip);
}

/* A fixed Huffman block, bits packed from the low end, codes written high bit first. */
typedef struct {
    uint8_t bytes[32];
    size_t bits;
} Bits;

static void put_bits(Bits *b, unsigned value, unsigned count, bool code) {
    for (unsigned i = 0; i < count; ++i) {
        const unsigned bit = value >> (code ? count - 1u - i : i) & 1u;
        CHECK(b->bits / 8 < sizeof b->bytes);
        b->bytes[b->bits / 8] |= (uint8_t)(bit << (unsigned)(b->bits % 8u));
        ++b->bits;
    }
}

/* "abc" as literals, then a match of 9 bytes at distance 3. */
static size_t fixed_stream(Bits *b) {
    *b = (Bits){0};
    put_bits(b, 1, 1, false); /* last block */
    put_bits(b, 1, 2, false); /* fixed codes */
    for (const char *p = "abc"; *p; ++p)
        put_bits(b, 0x30u + (unsigned)(unsigned char)*p, 8, true);
    put_bits(b, 263 - 256, 7, true); /* length 9 */
    put_bits(b, 2, 5, true);         /* distance 3 */
    put_bits(b, 0, 7, true);         /* end of block */
    return (b->bits + 7) / 8;
}

static void hand_archives(void) {
    uint8_t text[DET_DYNAMIC_RAW];
    for (size_t y = 0; y < DET_DYNAMIC_HEIGHT; ++y) {
        uint8_t *line = text + y * (DET_DYNAMIC_WIDTH + 1u);
        line[0] = 0;
        for (size_t x = 0; x < DET_DYNAMIC_WIDTH; ++x)
            line[1 + x] = det_dynamic_pixel((unsigned)x, (unsigned)y);
    }
    Bits bits;
    const size_t fixed_size = fixed_stream(&bits);
    const uint8_t stored[] = {1, 5, 0, 0xfa, 0xff, 'h', 'e', 'l', 'l', 'o'};
    const uint8_t bad_stored[] = {1, 5, 0, 0, 0, 'h', 'e', 'l', 'l', 'o'};
    const uint8_t reserved[] = {7, 0};
    const uint8_t *repeated = (const uint8_t *)"abcabcabcabc";
    const uint8_t *hello = (const uint8_t *)"hello";
    /* the raw deflate stream inside the zlib one: no 2 byte header, no 4 byte checksum */
    const uint8_t *dynamic = det_dynamic_zlib + 2;
    const size_t dynamic_size = det_dynamic_zlib_size - 6;
    const uint32_t text_crc = det_crc32(text, sizeof text), hello_crc = det_crc32(hello, 5);
    const Raw good[] = {
        {"dir/", NULL, 0, 0, 0, 0, 0},
        {"dir/plain", hello, 5, 5, hello_crc, 0, 0},
        {"dir/fixed", bits.bytes, fixed_size, 12, det_crc32(repeated, 12), 8, 0},
        {"dir/block", stored, sizeof stored, 5, hello_crc, 8, 0},
        {"dynamic", dynamic, dynamic_size, sizeof text, text_crc, 8, 0},
    };
    uint8_t archive[2048];
    size_t size = build(archive, good, 5, "an archive comment");
    det_note("hand-archive", archive, size);
    InstZip *zip = open_bytes(archive, size);
    CHECK(zip != NULL && inst_zip_count(zip) == 5);
    CHECK(inst_zip_is_directory(zip, 0) && !inst_zip_is_directory(zip, 1));
    expect_entry(zip, 1, &(Entry){"dir/plain", hello, 5});
    expect_entry(zip, 2, &(Entry){"dir/fixed", repeated, 12});
    expect_entry(zip, 3, &(Entry){"dir/block", hello, 5});
    expect_entry(zip, 4, &(Entry){"dynamic", text, sizeof text});
    inst_zip_close(zip);

    const Raw bad[] = {
        {"method", hello, 5, 5, hello_crc, 12, 0},
        {"encrypted", hello, 5, 5, hello_crc, 0, 1},
        {"checksum", hello, 5, 5, hello_crc ^ 1u, 0, 0},
        {"sizes", hello, 5, 4, hello_crc, 0, 0},
        {"cut", dynamic, dynamic_size / 2, sizeof text, text_crc, 8, 0},
        {"long", dynamic, dynamic_size, sizeof text + 1, text_crc, 8, 0},
        {"short", dynamic, dynamic_size, sizeof text - 1, text_crc, 8, 0},
        {"inverse", bad_stored, sizeof bad_stored, 5, hello_crc, 8, 0},
        {"reserved", reserved, sizeof reserved, 5, hello_crc, 8, 0},
    };
    const size_t bad_count = sizeof bad / sizeof bad[0];
    size = build(archive, bad, bad_count, "");
    zip = open_bytes(archive, size);
    CHECK(zip != NULL && inst_zip_count(zip) == bad_count);
    for (size_t i = 0; i < bad_count; ++i)
        expect_refused(zip, i, BIG);
    inst_zip_close(zip);

    /* the zip64 marker and a directory past the end */
    size = build(archive, good, 2, "");
    det_le16(archive + size - 22 + 10, 0xffff);
    CHECK(open_bytes(archive, size) == NULL);
    size = build(archive, good, 2, "");
    det_le32(archive + size - 22 + 16, (uint32_t)size);
    CHECK(open_bytes(archive, size) == NULL);
}

/* Every shorter prefix is refused. A byte flip anywhere never yields bytes that were not stored. */
static void damage(void) {
    const uint8_t *hello = (const uint8_t *)"hello";
    Bits bits;
    const size_t fixed_size = fixed_stream(&bits);
    const uint8_t *repeated = (const uint8_t *)"abcabcabcabc";
    const Raw good[] = {{"one", hello, 5, 5, det_crc32(hello, 5), 0, 0},
                        {"two", bits.bytes, fixed_size, 12, det_crc32(repeated, 12), 8, 0}};
    uint8_t archive[512];
    const size_t size = build(archive, good, 2, "");
    for (size_t cut = 0; cut < size; ++cut)
        CHECK(open_bytes(archive, cut) == NULL);
    unsigned long long survived = 0;
    for (size_t at = 0; at < size; ++at) {
        archive[at] ^= 0xffu;
        InstZip *zip = open_bytes(archive, size);
        for (size_t i = 0; zip && i < inst_zip_count(zip); ++i) {
            size_t got_size = 0;
            uint8_t *got = inst_zip_extract(zip, i, BIG, &got_size, NULL, 0);
            if (got) {
                CHECK((got_size == 5 && memcmp(got, hello, 5) == 0) ||
                      (got_size == 12 && memcmp(got, repeated, 12) == 0));
                ++survived;
                free(got);
            }
        }
        inst_zip_close(zip);
        archive[at] ^= 0xffu;
    }
    det_note_number("extracted-after-flip", survived);
}

void det_zip_area(void) {
    CHECK(inst_zip_crc32("123456789", 9) == 0xcbf43926u);
    CHECK(inst_zip_crc32(NULL, 0) == 0);
    static uint8_t pattern[BIG];
    for (size_t i = 0; i < BIG; ++i)
        pattern[i] = (uint8_t)(i * 7u + i / 251u);
    writer_archives(pattern);
    writer_refusals();
    writer_many();
    hand_archives();
    damage();
}
