/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile and odd sized PNG, WAV, MIDI, ZIP, texture, world and pack.json input. Every damaged
 * buffer is an exact size heap copy, so a read past its end is seen by the address sanitizer. */
#include "../test_text.h"
#include "packaging/native/inst.h"
#include "packaging/native/inst_midi.h"
#include "packaging/native/inst_png.h"
#include "packaging/native/inst_texture.h"
#include "packaging/native/inst_wav.h"
#include "packaging/native/inst_world.h"
#include "packaging/native/inst_zip.h"
#include "test_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ZIP_PATH "installer_edges.zip"

static uint32_t next_random(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    return *state = x;
}

static uint8_t *exact_copy(const void *bytes, size_t size) {
    uint8_t *out = malloc(size ? size : 1);
    Test_Check(out != NULL, "memory for a copy");
    if (size)
        memcpy(out, bytes, size);
    return out;
}

static void be32_put(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24u);
    p[1] = (uint8_t)(v >> 16u);
    p[2] = (uint8_t)(v >> 8u);
    p[3] = (uint8_t)v;
}

static void le16_put(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8u);
}

static void le32_put(uint8_t *p, uint32_t v) {
    le16_put(p, v);
    le16_put(p + 2, v >> 16u);
}

/* ---- PNG ---- */

static const uint8_t k_signature[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};

typedef struct {
    uint8_t bytes[4096];
    size_t size;
} File;

static void chunk(File *f, const char *type, const void *body, size_t length) {
    uint8_t *p = f->bytes + f->size;
    be32_put(p, (uint32_t)length);
    memcpy(p + 4, type, 4);
    if (length)
        memcpy(p + 8, body, length);
    be32_put(p + 8 + length, inst_zip_crc32(p + 4, length + 4));
    f->size += length + 12;
}

static void png_start(File *f, uint32_t width, uint32_t height, uint8_t depth, uint8_t type) {
    uint8_t header[13] = {0};
    be32_put(header, width);
    be32_put(header + 4, height);
    header[8] = depth;
    header[9] = type;
    memcpy(f->bytes, k_signature, 8);
    f->size = 8;
    chunk(f, "IHDR", header, sizeof header);
}

/* A 1x1 gray image: one stored block holding the filter byte and the pixel. */
static const uint8_t k_zlib_pixel[] = {0x78, 0x01, 0x01, 0x02, 0x00, 0xfd, 0xff,
                                       0x00, 0x7f, 0x00, 0x81, 0x00, 0x80};

static int png_try(const uint8_t *bytes, size_t size) {
    uint8_t *copy = exact_copy(bytes, size);
    InstPng png;
    int result = inst_png_read(copy, size, &png);
    Test_Check(result == 0 || (!png.rows && !png.extra), "a refused PNG leaves nothing behind");
    inst_png_free(&png);
    free(copy);
    return result;
}

static void png_round_trip(uint32_t width, uint32_t height, uint8_t depth, uint8_t type) {
    InstPng image = {.width = width, .height = height, .depth = depth, .type = type};
    image.stride = inst_png_stride(width, depth, type);
    Test_Check(image.stride > 0, "a stride for the size");
    image.rows = malloc(image.stride * height);
    Test_Check(image.rows != NULL, "memory for rows");
    uint32_t seed = width * 31u + height;
    for (size_t i = 0; i < image.stride * height; ++i)
        image.rows[i] = (uint8_t)next_random(&seed);
    if (type == INST_PNG_INDEXED) {
        image.palette_count = (size_t)1 << depth;
        image.alpha_count = 1;
    }
    uint8_t *file = NULL;
    size_t size = 0;
    Test_Check(inst_png_write(&image, &file, &size) == 0, "the image writes");
    InstPng back;
    Test_Check(inst_png_read(file, size, &back) == 0, "the image reads");
    Test_Check(back.width == width && back.height == height && back.stride == image.stride &&
                   !memcmp(back.rows, image.rows, image.stride * height),
               "the pixels come back");
    inst_png_free(&back);
    free(file);
    free(image.rows);
}

static void png_private_chunk(void) {
    uint8_t rows[1] = {9}, extra[3] = {1, 2, 3};
    const InstPng image = {.width = 1,
                           .height = 1,
                           .depth = 8,
                           .type = INST_PNG_GRAY,
                           .stride = 1,
                           .rows = rows,
                           .extra = extra,
                           .extra_size = sizeof extra};
    uint8_t *file = NULL;
    size_t size = 0;
    Test_Check(inst_png_write(&image, &file, &size) == 0, "the private chunk writes");
    InstPng back;
    Test_Check(inst_png_read(file, size, &back) == 0 && back.extra_size == sizeof extra &&
                   !memcmp(back.extra, extra, sizeof extra),
               "and comes back");
    /* The caller releases extra here: inst_png_free does not. */
    free(back.extra);
    back.extra = NULL;
    inst_png_free(&back);
    free(file);
}

static void png_sizes(void) {
    png_private_chunk();
    png_round_trip(1, 1, 4, INST_PNG_GRAY);
    png_round_trip(1, 1, 8, INST_PNG_RGB);
    png_round_trip(1, 1, 8, INST_PNG_RGBA);
    png_round_trip(1, 1, 4, INST_PNG_INDEXED);
    png_round_trip(1337, 777, 4, INST_PNG_GRAY);
    png_round_trip(419, 1999, 4, INST_PNG_INDEXED);
    Test_Check(inst_png_stride(1337, 4, INST_PNG_GRAY) == 669, "odd 4 bit stride rounds up");
    Test_Check(!inst_png_stride(0, 8, INST_PNG_GRAY), "no stride at width 0");
    Test_Check(!inst_png_stride(INST_PNG_MAX_SIDE + 1, 8, INST_PNG_GRAY),
               "no stride past the side");
    Test_Check(!inst_png_stride(UINT32_MAX, 8, INST_PNG_RGBA), "no stride for a huge width");
    Test_Check(!inst_png_stride(1, 16, INST_PNG_GRAY), "no 16 bit depth");
    Test_Check(!inst_png_stride(1, 4, INST_PNG_RGB), "no 4 bit RGB");
    Test_Check(!inst_png_stride(1, 8, 4), "no gray with alpha");

    uint8_t rows[4] = {0};
    const InstPng good = {
        .width = 1, .height = 1, .depth = 8, .type = INST_PNG_GRAY, .stride = 1, .rows = rows};
    InstPng bad[10];
    for (size_t i = 0; i < 10; ++i)
        bad[i] = good;
    bad[0].width = 0;
    bad[1].height = 0;
    bad[2].height = INST_PNG_MAX_SIDE + 1;
    bad[3].stride = 2;
    bad[4].rows = NULL;
    bad[5].palette_count = 1;
    bad[6].type = INST_PNG_INDEXED;
    bad[7].type = INST_PNG_INDEXED;
    bad[7].palette_count = 257;
    bad[8].extra_size = 1;
    bad[9].height = UINT32_MAX;
    for (size_t i = 0; i < 10; ++i) {
        uint8_t *file = rows;
        size_t size = 1;
        Test_Check(inst_png_write(&bad[i], &file, &size) == -1 && !file && !size,
                   "a bad image does not write");
    }
}

static void png_hostile(void) {
    File f = {0};
    png_start(&f, 1, 1, 8, INST_PNG_GRAY);
    chunk(&f, "IDAT", k_zlib_pixel, sizeof k_zlib_pixel);
    chunk(&f, "IEND", NULL, 0);
    Test_Check(png_try(f.bytes, f.size) == 0, "the hand built 1x1 reads");
    for (size_t n = 0; n < f.size; ++n)
        Test_Check(png_try(f.bytes, n) == -1, "every truncation is refused");
    for (size_t i = 0; i < f.size; ++i) {
        const uint8_t kept = f.bytes[i];
        f.bytes[i] = (uint8_t)(kept ^ 0x40u);
        Test_Check(png_try(f.bytes, f.size) == -1, "every flipped byte is refused");
        f.bytes[i] = kept;
    }
    Test_Check(png_try(f.bytes, f.size + 1) == -1, "trailing bytes are refused");
    be32_put(f.bytes + 8, 0xffffffffu);
    Test_Check(png_try(f.bytes, f.size) == -1, "a huge chunk length is refused");

    const uint32_t sides[][2] = {{0, 0},      {0, 1},          {1, 0},          {4097, 1},
                                 {1, 4097},   {UINT32_MAX, 1}, {1, UINT32_MAX}, {0x10000, 0x10000},
                                 {4096, 4096}};
    for (size_t i = 0; i < sizeof sides / sizeof *sides; ++i) {
        png_start(&f, sides[i][0], sides[i][1], 8, INST_PNG_RGBA);
        chunk(&f, "IDAT", k_zlib_pixel, sizeof k_zlib_pixel);
        chunk(&f, "IEND", NULL, 0);
        Test_Check(png_try(f.bytes, f.size) == -1, "a size the data cannot fill is refused");
    }
    for (int field = 10; field < 13; ++field) {
        uint8_t header[13] = {0, 0, 0, 1, 0, 0, 0, 1, 8, INST_PNG_GRAY};
        header[field] = 1;
        memcpy(f.bytes, k_signature, 8);
        f.size = 8;
        chunk(&f, "IHDR", header, sizeof header);
        chunk(&f, "IDAT", k_zlib_pixel, sizeof k_zlib_pixel);
        chunk(&f, "IEND", NULL, 0);
        Test_Check(png_try(f.bytes, f.size) == -1, "compression, filter and interlace must be 0");
    }

    uint8_t zlib[sizeof k_zlib_pixel];
    memcpy(zlib, k_zlib_pixel, sizeof zlib);
    zlib[7] = 5;                              /* filter type past Paeth, with the checksum redone */
    be32_put(zlib + 9, (139u << 16u) | 133u); /* Adler-32 of the bytes 05 7f */
    png_start(&f, 1, 1, 8, INST_PNG_GRAY);
    chunk(&f, "IDAT", zlib, sizeof zlib);
    chunk(&f, "IEND", NULL, 0);
    Test_Check(png_try(f.bytes, f.size) == -1, "an unknown filter is refused");

    const uint8_t colours[6] = {0};
    const struct {
        const char *first, *second;
        size_t first_size, second_size;
    } order[] = {{"PLTE", "PLTE", 6, 6}, {"PLTE", "tRNS", 6, 3}, {"tRNS", "PLTE", 1, 6},
                 {"PLTE", "ABCD", 6, 0}, {"PLTE", "IHDR", 6, 0}, {"PLTE", "IEND", 6, 1}};
    for (size_t i = 0; i < sizeof order / sizeof *order; ++i) {
        png_start(&f, 1, 1, 8, INST_PNG_INDEXED);
        chunk(&f, order[i].first, colours, order[i].first_size);
        chunk(&f, order[i].second, colours, order[i].second_size);
        chunk(&f, "IDAT", k_zlib_pixel, sizeof k_zlib_pixel);
        chunk(&f, "IEND", NULL, 0);
        Test_Check(png_try(f.bytes, f.size) == -1, "a wrong chunk set is refused");
    }

    uint32_t seed = 0x1234567u;
    for (int round = 0; round < 400; ++round) {
        uint8_t noise[64] = {0x78, 0x01};
        const size_t length = 2 + next_random(&seed) % 62;
        for (size_t i = 2; i < length; ++i)
            noise[i] = (uint8_t)next_random(&seed);
        png_start(&f, 8, 8, 8, INST_PNG_GRAY);
        chunk(&f, "IDAT", noise, length);
        chunk(&f, "IEND", NULL, 0);
        Test_Check(png_try(f.bytes, f.size) == -1, "noise is no deflate stream");
    }
}

/* ---- WAV ---- */

static int wav_try(const uint8_t *bytes, size_t size, size_t frames, uint8_t *adpcm) {
    static const int16_t book[16] = {0};
    uint8_t *copy = exact_copy(bytes, size);
    int result = inst_wav_read(copy, size, frames, book, 1, adpcm);
    free(copy);
    return result;
}

static void wav_edges(void) {
    static const int16_t book[16] = {0};
    const uint8_t source[27] = {0x20, 0x12, 0x34, 0, 0, 0, 0, 0, 0, 0x30, 0x7f};
    uint8_t *file = NULL, back[27];
    size_t size = 0;
    Test_Check(inst_wav_write(source, 0, book, 1, &file, &size) == -1, "no frames");
    Test_Check(inst_wav_write(source, 1, book, 0, &file, &size) == -1, "no predictors");
    Test_Check(inst_wav_write(source, 1, book, 17, &file, &size) == -1, "too many predictors");
    Test_Check(inst_wav_write(source, 0x40000000u / 32 + 1, book, 1, &file, &size) == -1,
               "too many frames");
    Test_Check(inst_wav_write(source, 3, book, 1, &file, &size) == 0, "three frames write");
    Test_Check(size % 2 == 0, "an odd kept chunk is padded");
    Test_Check(wav_try(file, size, 3, back) == 0 && !memcmp(back, source, sizeof back),
               "the frames come back");

    for (size_t n = 0; n < size; ++n) {
        const int result = wav_try(file, n, 3, back);
        Test_Check(n >= 46 || result == -1, "no samples, no sound");
    }
    Test_Check(wav_try(file, size, 40, (uint8_t[360]){0}) == 0,
               "a short file is padded with silence");

    /* 44 bytes of head, 96 of samples, then the kept chunk's 8 byte head and 27 frame bytes and one
     * pad */
    Test_Check(size == 176, "the file's layout");
    uint8_t *edit = exact_copy(file, size);
    le32_put(edit + 40, 0xffffffffu);
    Test_Check(wav_try(edit, size, 3, back) == 0, "a data length past the file is cut");
    le32_put(edit + 40, 0);
    Test_Check(wav_try(edit, size, 3, back) == -1, "an empty data chunk");
    memcpy(edit, file, size);
    le32_put(edit + 16, 15);
    Test_Check(wav_try(edit, size, 3, back) == -1, "a short fmt chunk");
    const size_t fields[] = {20, 22, 34};
    for (size_t i = 0; i < 3; ++i) {
        memcpy(edit, file, size);
        le16_put(edit + fields[i], 2);
        Test_Check(wav_try(edit, size, 3, back) == -1, "only mono 16 bit PCM");
    }
    memcpy(edit, file, size);
    edit[44 + 96 + 8] = 0x0f; /* the kept frame names a predictor the book lacks */
    Test_Check(wav_try(edit, size, 3, back) == 0 && back[0] != 0x0f,
               "a bad kept frame is encoded again");
    memcpy(edit, "RIFX", 4);
    Test_Check(wav_try(edit, size, 3, back) == -1, "not RIFF");
    free(edit);
    free(file);
}

/* ---- MIDI ---- */

static size_t song(uint8_t *seq, const uint8_t *track, size_t length) {
    memset(seq, 0, 68);
    be32_put(seq, 68);
    be32_put(seq + 64, 48);
    memcpy(seq + 68, track, length);
    return 68 + length;
}

static int song_try(const uint8_t *seq, size_t size) {
    uint8_t *copy = exact_copy(seq, size), *mid = NULL;
    size_t mid_size = 0;
    int result = inst_midi_write(copy, size, false, &mid, &mid_size);
    Test_Check((inst_midi_loops(copy, size) < 0) == (result < 0), "both readers agree");
    free(mid);
    free(copy);
    return result;
}

static int mid_try(const uint8_t *mid, size_t size) {
    uint8_t *copy = exact_copy(mid, size), seq[256];
    int result = inst_midi_read(copy, size, sizeof seq, seq);
    free(copy);
    return result;
}

static void midi_edges(void) {
    static const uint8_t track[] = {0x00, 0x90, 60, 100, 10, 0x05, 0xff, 0x2f};
    uint8_t seq[128], back[128], edit[128];
    const size_t size = song(seq, track, sizeof track);
    uint8_t *mid = NULL;
    size_t mid_size = 0;
    Test_Check(inst_midi_write(seq, size, true, &mid, &mid_size) == 0, "the song writes");
    Test_Check(inst_midi_read(mid, mid_size, size, back) == 0 && !memcmp(seq, back, size),
               "and reads back exactly");
    Test_Check(inst_midi_read(mid, mid_size, 67, back) == -1, "no room for the header");
    for (size_t n = 0; n < mid_size; ++n) {
        const int result = mid_try(mid, n);
        Test_Check(n >= 22 || result == -1, "no whole track, no song");
    }
    free(mid);

    for (size_t n = 0; n < size; ++n)
        Test_Check(song_try(seq, n) == -1, "every truncated sequence is refused");
    const uint32_t divisions[] = {0, 32768, UINT32_MAX};
    for (size_t i = 0; i < 3; ++i) {
        memcpy(edit, seq, size);
        be32_put(edit + 64, divisions[i]);
        Test_Check(song_try(edit, size) == -1, "a division out of range");
    }
    const uint32_t offsets[] = {0, 1, 67, (uint32_t)size, UINT32_MAX};
    for (size_t i = 0; i < 5; ++i) {
        memcpy(edit, seq, size);
        be32_put(edit, offsets[i]);
        Test_Check(song_try(edit, size) == -1, "a track offset out of range");
    }
    static const uint8_t broken[][12] = {
        {0x00, 0xfe, 0x00, 0x09, 0x04},             /* a copy from before the tracks */
        {0x00, 0xfe, 0xff, 0xff, 0xff},             /* a copy far before the file */
        {0x00, 0x3c, 0x40, 0x00, 0x00, 0xff, 0x2f}, /* running status with none */
        {0x80, 0x80, 0x80, 0x80, 0x00, 0xff, 0x2f}, /* a five byte number */
        {0x00, 0xff, 0x2d, 0, 0, 0, 0, 0, 7},       /* a loop shorter than itself */
        {0x00, 0xff, 0x51, 0, 0, 0, 0x00, 0xff},    /* tempo 0 */
        {0x00, 0xff, 0x2e, 0x80, 0xff},             /* a track id past 127 */
        {0x00, 0x90, 0x80, 0x10, 0x01},             /* a key past 127 */
    };
    for (size_t i = 0; i < sizeof broken / sizeof *broken; ++i)
        Test_Check(song_try(edit, song(edit, broken[i], sizeof broken[i])) == -1,
                   "a broken track is refused");

    uint8_t file[512] = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 1, 0, 48};
    static const uint8_t slot[] = {'M',  'T',  'r', 'k', 0,   0,   0,   10,   0,
                                   0xff, 0x7f, 6,   'M', 'W', 'S', 'Q', 0x54, 16};
    memcpy(file + 14, slot, sizeof slot);
    Test_Check(mid_try(file, 14) == -1, "no track");
    Test_Check(mid_try(file, 14 + sizeof slot) == -1, "a slot past the sixteenth");
    file[14 + sizeof slot - 1] = 3;
    memcpy(file + 14 + sizeof slot, slot, sizeof slot);
    file[14 + 2 * sizeof slot - 1] = 3;
    Test_Check(mid_try(file, 14 + 2 * sizeof slot) == -1, "two tracks in one slot");
    be32_put(file + 18, UINT32_MAX);
    Test_Check(mid_try(file, 14 + sizeof slot) == -1, "a track length past the file");
    be32_put(file + 4, UINT32_MAX);
    Test_Check(mid_try(file, 14 + sizeof slot) == -1, "a header length past the file");
    be32_put(file + 4, 6);
    for (size_t i = 0; i < 17; ++i) {
        static const uint8_t empty[8] = {'M', 'T', 'r', 'k'};
        memcpy(file + 14 + 8 * i, empty, 8);
    }
    Test_Check(mid_try(file, 14 + 8 * 16) == 0, "sixteen empty tracks");
    Test_Check(mid_try(file, 14 + 8 * 17) == -1, "seventeen tracks");
    file[12] = 0x80;
    Test_Check(mid_try(file, 22) == -1, "SMPTE time");

    uint8_t header[INST_SONG_HEADER_BYTES];
    const char *json = "{\"volume\": 4294967296, \"fade\": 1, \"extra\": 1}";
    Test_Check(inst_song_json_read(json, strlen(json), header) == -1, "volume past 32 bits");
    Test_Check(inst_song_json_read("", 0, header) == -1, "empty song header");
}

/* ---- ZIP ---- */

static void file_put(const void *bytes, size_t size) {
    /* A new file: rewriting one in place makes some file systems flush it. None there yet is fine.
     */
    Test_Remove(ZIP_PATH);
    FILE *f = fopen(ZIP_PATH, "wb");
    Test_Check(f && fwrite(bytes, 1, size, f) == size && !fclose(f), "the fixture writes");
}

/* One entry "a" holding the data: local header, data, directory, end record. */
static size_t zip_one(uint8_t *z, uint16_t method, const void *data, size_t packed, size_t unpacked,
                      uint32_t crc) {
    memset(z, 0, 160);
    le32_put(z, 0x04034b50u);
    le16_put(z + 26, 1);
    z[30] = 'a';
    memcpy(z + 31, data, packed);
    uint8_t *d = z + 31 + packed;
    le32_put(d, 0x02014b50u);
    le16_put(d + 10, method);
    le32_put(d + 16, crc);
    le32_put(d + 20, (uint32_t)packed);
    le32_put(d + 24, (uint32_t)unpacked);
    le16_put(d + 28, 1);
    d[46] = 'a';
    uint8_t *e = d + 47;
    le32_put(e, 0x06054b50u);
    le16_put(e + 8, 1);
    le16_put(e + 10, 1);
    le32_put(e + 12, 47);
    le32_put(e + 16, (uint32_t)(31 + packed));
    return 31 + packed + 47 + 22;
}

/* 1 when the archive does not open, 2 when its entry is refused, 0 when the entry reads. */
static int zip_try(const uint8_t *z, size_t size, size_t maximum) {
    file_put(z, size);
    char error[128] = "";
    InstZip *zip = inst_zip_open(ZIP_PATH, error, sizeof error);
    if (!zip) {
        Test_Check(error[0], "a refused archive says why");
        return 1;
    }
    int result = 0;
    if (inst_zip_count(zip)) {
        size_t n = 99;
        void *data = inst_zip_extract(zip, 0, maximum, &n, error, sizeof error);
        Test_Check(data || (!n && error[0]), "a refused entry says why");
        result = data ? 0 : 2;
        free(data);
    }
    inst_zip_close(zip);
    return result;
}

static void zip_writer(void) {
    char error[128];
    Test_Check(!inst_zip_writer_create("", error, sizeof error), "no empty path");
    InstZipWriter *w = inst_zip_writer_create(ZIP_PATH, error, sizeof error);
    Test_Check(w != NULL, "the writer opens");
    static char long_name[4098];
    memset(long_name, 'n', sizeof long_name - 1);
    const char *bad[] = {NULL, "",    "/",   "/a",     "a/",   "a//b",   ".",
                         "..", "./a", "a/.", "a/../b", "a\\b", long_name};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(inst_zip_writer_add(w, bad[i], "x", 1) == -1, "a hostile name is refused");
    Test_Check(inst_zip_writer_add(w, "a", NULL, 1) == -1, "no data with a size");
    const size_t big = (size_t)1337 * 77;
    uint8_t *data = malloc(big);
    Test_Check(data != NULL, "memory for an entry");
    uint32_t seed = 7;
    for (size_t i = 0; i < big; ++i)
        data[i] = (uint8_t)next_random(&seed);
    Test_Check(!inst_zip_writer_add(w, "empty", NULL, 0) &&
                   !inst_zip_writer_add(w, "one", data, 1) &&
                   !inst_zip_writer_add(w, "dir/big", data, big),
               "entries of 0, 1 and many bytes");
    Test_Check(inst_zip_writer_add(w, "one", data, 1) == -1, "no second entry of one name");
    Test_Check(inst_zip_writer_count(w) == 3, "three entries");
    Test_Check(!inst_zip_writer_finish(w, error, sizeof error), "the archive finishes");

    InstZip *zip = inst_zip_open(ZIP_PATH, error, sizeof error);
    Test_Check(zip && inst_zip_count(zip) == 3 && !inst_zip_is_directory(zip, 2), "it opens again");
    size_t n = 0;
    void *out = inst_zip_extract(zip, 2, big, &n, error, sizeof error);
    Test_Check(out && n == big && !memcmp(out, data, big), "the big entry comes back");
    free(out);
    Test_Check(!inst_zip_extract(zip, 2, big - 1, &n, error, sizeof error), "over the limit");
    inst_zip_close(zip);
    free(data);
}

static void zip_hostile(void) {
    uint8_t z[160];
    const uint32_t crc = inst_zip_crc32("hi", 2);
    const size_t size = zip_one(z, 0, "hi", 2, 2, crc);
    Test_Check(zip_try(z, size, 2) == 0, "the hand built archive reads");
    Test_Check(zip_try(z, size, 1) == 2, "maximum is kept");
    /* Each case is a file, so the middle is sampled and both ends are walked. */
    for (size_t n = 0; n < size; n += n < 4 || n + 4 > size ? 1 : 7)
        Test_Check(zip_try(z, n, 100) == 1, "a truncation is refused");

    const size_t dir = 33, end = dir + 47;
    const struct {
        size_t at;
        unsigned width;
        uint32_t value;
        int expect;
    } edits[] = {
        {end + 10, 2, 0xffff, 1},
        {end + 10, 2, 2, 1},
        {end + 12, 4, UINT32_MAX, 1},
        {end + 12, 4, 0x7fffffff, 1},
        {end + 16, 4, 0x7fffffff, 1},
        {end + 12, 4, 45, 1},
        {dir, 4, 0, 1},
        {dir + 28, 2, 0xffff, 1},
        {dir + 30, 2, 0xffff, 1},
        {dir + 8, 2, 1, 2},
        {dir + 10, 2, 99, 2},
        {dir + 16, 4, 0, 2},
        {dir + 20, 4, 3, 2},
        {dir + 24, 4, UINT32_MAX, 2},
        {dir + 42, 4, UINT32_MAX, 2},
        {dir + 42, 4, 1, 2},
        {0, 4, 0, 2},
        {26, 2, 0xffff, 2},
        {28, 2, 0xffff, 2},
    };
    for (size_t i = 0; i < sizeof edits / sizeof *edits; ++i) {
        zip_one(z, 0, "hi", 2, 2, crc);
        if (edits[i].width == 2)
            le16_put(z + edits[i].at, edits[i].value);
        else
            le32_put(z + edits[i].at, edits[i].value);
        Test_Check(zip_try(z, size, 100) == edits[i].expect, "a hostile field is refused");
    }

    static const uint8_t stored[] = {0x01, 0x02, 0x00, 0xfd, 0xff, 'h', 'i'};
    Test_Check(zip_try(z, zip_one(z, 8, stored, sizeof stored, 2, crc), 100) == 0,
               "a stored deflate block");
    for (size_t n = 0; n < sizeof stored; ++n)
        Test_Check(zip_try(z, zip_one(z, 8, stored, n, 2, crc), 100) == 2, "a truncated stream");
    Test_Check(zip_try(z, zip_one(z, 8, stored, sizeof stored, 3, crc), 100) == 2,
               "a size too long");
    Test_Check(zip_try(z, zip_one(z, 8, stored, sizeof stored, 1, crc), 100) == 2,
               "a size too short");
    uint32_t seed = 99;
    for (int round = 0; round < 24; ++round) {
        uint8_t noise[48];
        for (size_t i = 0; i < sizeof noise; ++i)
            noise[i] = (uint8_t)next_random(&seed);
        Test_Check(zip_try(z, zip_one(z, 8, noise, sizeof noise, 64, 0), 100) != 0,
                   "noise is refused");
    }
    Test_Check(!inst_zip_open("no_such_archive.zip", NULL, 0), "a missing file");
    Test_Check(!remove(ZIP_PATH), "the fixture goes");
}

/* ---- textures ---- */

static void texture_round_trip(unsigned bits, unsigned width, unsigned height, unsigned colors) {
    const size_t bytes = inst_texture_pixel_bytes(bits, width, height);
    uint8_t *pixels = malloc(bytes), *back = malloc(bytes), palette[512], palette_back[512];
    Test_Check(pixels && back, "memory for a texture");
    uint32_t seed = width + height + bits;
    for (size_t i = 0; i < bytes; ++i)
        pixels[i] = (uint8_t)next_random(&seed);
    /* Zero row padding, so no private chunk is written: decoding one leaks, see png_private_chunk.
     */
    const size_t row = inst_texture_row_bytes(bits, width), used = (size_t)width * bits / 8;
    for (unsigned y = 0; y < height; ++y) {
        uint8_t *tail = pixels + y * row + used;
        size_t n = row - used;
        if ((size_t)width * bits % 8) {
            *tail = (uint8_t)(*tail & 0xf0u);
            ++tail;
            --n;
        }
        memset(tail, 0, n);
    }
    for (size_t i = 0; i < sizeof palette; ++i)
        palette[i] = (uint8_t)next_random(&seed);
    uint8_t *png = NULL;
    size_t size = 0;
    Test_Check(inst_texture_encode(bits, width, height, colors, pixels, colors ? palette : NULL,
                                   &png, &size) == 0,
               "the texture encodes");
    Test_Check(inst_texture_decode(bits, width, height, colors, png, size, back,
                                   colors ? palette_back : NULL) == 0,
               "and decodes");
    Test_Check(!memcmp(pixels, back, bytes) && !memcmp(palette, palette_back, 2 * (size_t)colors),
               "byte for byte");
    Test_Check(
        inst_texture_decode(bits, width + 1, height, colors, png, size, back, palette_back) == -1,
        "another width is refused");
    Test_Check(
        inst_texture_decode(bits, width, height, colors, png, size / 2, back, palette_back) == -1,
        "a cut file is refused");
    free(png);
    free(pixels);
    free(back);
}

static void texture_edges(void) {
    Test_Check(!inst_texture_convertible(8, 0, 0, 0), "0x0");
    Test_Check(!inst_texture_convertible(8, 4097, 1, 0), "too wide");
    Test_Check(!inst_texture_convertible(8, 1, UINT32_MAX, 0), "too high");
    Test_Check(!inst_texture_convertible(3, 1, 1, 0), "no 3 bit texture");
    Test_Check(!inst_texture_convertible(4, 1, 1, 17), "too many colours");
    Test_Check(!inst_texture_convertible(16, 1, 1, 1), "no palette at 16 bits");
    Test_Check(inst_texture_row_bytes(4, 1) == 8 && inst_texture_row_bytes(4, 1337) == 672 &&
                   inst_texture_row_bytes(16, 419) == 840,
               "rows pad to 8 bytes");
    texture_round_trip(4, 1, 1, 0);
    texture_round_trip(8, 1, 1, 256);
    texture_round_trip(16, 1, 1, 0);
    texture_round_trip(32, 1, 1, 0);
    texture_round_trip(4, 1337, 77, 16);
    texture_round_trip(16, 419, 19, 0);
}

/* ---- world packs ---- */

static size_t pack3(uint8_t *out, const uint8_t *a, size_t an, const uint8_t *b, size_t bn,
                    const uint8_t *c, size_t cn) {
    be32_put(out, 3);
    be32_put(out + 4, 20);
    be32_put(out + 8, (uint32_t)(20 + an));
    be32_put(out + 12, (uint32_t)(20 + an + bn));
    be32_put(out + 16, (uint32_t)(20 + an + bn + cn));
    memcpy(out + 20, a, an);
    memcpy(out + 20 + an, b, bn);
    memcpy(out + 20 + an + bn, c, cn);
    return 20 + an + bn + cn;
}

static void world_edges(void) {
    uint8_t pack[16] = {0};
    const uint8_t *out;
    size_t length;
    const uint32_t counts[] = {0, 3, 0x40000000u, UINT32_MAX};
    for (size_t i = 0; i < 4; ++i) {
        be32_put(pack, counts[i]);
        Test_Check(!inst_world_pack_count(pack, sizeof pack), "a count the pack cannot hold");
        Test_Check(inst_world_pack_section(pack, sizeof pack, 0, &out, &length) == -1,
                   "and no section");
    }
    be32_put(pack, 1);
    be32_put(pack + 4, 12);
    be32_put(pack + 8, 17);
    Test_Check(inst_world_pack_section(pack, sizeof pack, 0, &out, &length) == -1,
               "an end past the pack");
    be32_put(pack + 8, 11);
    Test_Check(inst_world_pack_section(pack, sizeof pack, 0, &out, &length) == -1,
               "an end before the start");
    be32_put(pack + 8, 16);
    Test_Check(inst_world_pack_section(pack, sizeof pack, 1, &out, &length) == -1,
               "an index past the count");
    Test_Check(!inst_world_pack_count(pack, 7), "too short for a pack");
    InstWorldAudit audit;
    Test_Check(inst_world_audit(pack, sizeof pack, &audit) == -1, "no root table");

    /* one CI8 frame of 1x1 with a palette of one colour */
    uint8_t frames[16] = {0}, palettes[16] = {0}, block[64], info[4] = {0, 0, 0, 0};
    be32_put(frames, 1);
    be32_put(frames + 4, 12);
    be32_put(frames + 8, 13);
    frames[12] = 200; /* past the palette */
    be32_put(palettes, 1);
    be32_put(palettes + 4, 12);
    be32_put(palettes + 8, 14);
    size_t size = pack3(block, info, 4, frames, 13, palettes, 14);
    InstWorldTexture shape;
    InstWorldImage image;
    Test_Check(inst_world_texture_shape(block, size, &shape) == 0 && shape.width == 1 &&
                   shape.height == 1,
               "a 1x1 texture");
    Test_Check(inst_world_texture_rgba(block, size, 0, 0, &image) == 0 && !image.rgba[3],
               "an index past the palette is transparent");
    free(image.rgba);
    Test_Check(inst_world_texture_rgba(block, size, 1, 0, &image) == -1, "no such frame");
    Test_Check(inst_world_texture_rgba(block, size, 0, SIZE_MAX, &image) == -1, "no such palette");
    for (size_t n = 0; n < size; ++n) {
        uint8_t *copy = exact_copy(block, n);
        if (inst_world_texture_rgba(copy, n, 0, 0, &image) == 0)
            free(image.rgba);
        (void)inst_world_texture_shape(copy, n, &shape);
        free(copy);
    }
    info[2] = info[3] = 255;
    size = pack3(block, info, 4, frames, 13, palettes, 14);
    Test_Check(inst_world_texture_shape(block, size, &shape) == -1,
               "a huge log2 size needs the texels");
    Test_Check(inst_world_texture_rgba(block, size, 0, 0, &image) == -1, "and does not decode");
    info[0] = 6;
    size = pack3(block, info, 4, frames, 13, palettes, 14);
    Test_Check(inst_world_texture_rgba(block, size, 0, 0, &image) == -1, "no such format");
}

/* ---- pack.json ---- */

#define HEX "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define HEAD "{\"format\":2,\"game\":\"g\",\"dump\":{\"id\":\"d\",\"sha256\":\"" HEX "\"}"
#define ENTRY(path, size) "{\"path\":\"" path "\",\"size\":" size ",\"sha256\":\"" HEX "\"}"
#define SPRITE(index, start, size, id, tags)                                                       \
    "{\"index\":" index ",\"start\":" start ",\"size\":" size ",\"id\":" id ",\"tags\":\"" tags    \
    "\"}"
#define WORLD(body) HEAD ",\"world\":{\"overlay\":1,\"pristine\":\"" HEX "\"," body "}}"

static int manifest_try(const char *text) {
    char *copy = (char *)exact_copy(text, strlen(text) + 1);
    InstManifest m;
    int result = inst_manifest_parse(copy, &m);
    Test_Check(result == 0 || !m.world, "a refused manifest owns nothing");
    inst_manifest_release(&m);
    free(copy);
    return result;
}

static void manifest_edges(void) {
    const char *good = WORLD("\"sprites\":[" SPRITE(
        "0", "8", "8", "65535", "01") "],"
                                      "\"merges\":[{\"into\":1,\"from\":[2,3]}],"
                                      "\"remaps\":[{\"texture\":2,\"into\":1,\"map\":[0,1,2,3]}]");
    InstManifest m;
    Test_Check(inst_manifest_parse(good, &m) == 0, "a full manifest parses");
    char out[2048];
    const size_t length = inst_manifest_format(&m, out, sizeof out);
    Test_Check(length && manifest_try(out) == 0, "its text parses");
    char *tight = malloc(length + 1);
    Test_Check(tight && !inst_manifest_format(&m, tight, length), "no room for the NUL");
    Test_Check(inst_manifest_format(&m, tight, length + 1) == length, "exact room");
    Test_Check(!inst_manifest_format(&m, tight, 0) && !inst_manifest_format(&m, tight, 1),
               "no room at all");
    free(tight);
    inst_manifest_release(&m);
    for (size_t n = 0; n + 1 < length; ++n) {
        char cut[2048];
        memcpy(cut, out, n);
        cut[n] = 0;
        Test_Check(manifest_try(cut) == -1, "every truncation is refused");
    }

    Test_Check(inst_manifest_parse("{\"format\":3,garbage", &m) == 0 && m.format == 3,
               "another format");
    static const char *const bad[] = {
        "",
        "[]",
        "{\"format\":0}",
        "{\"format\":02}",
        "{\"format\":-2}",
        "{\"format\":9999999999999999999999}",
        "{\"game\":\"g\",\"format\":2}",
        HEAD "}x",
        HEAD ",}",
        HEAD ",\"game\":\"g\"}",
        HEAD ",\"extracted\":\"\\n\"}",
        HEAD ",\"source_order\":\"z65\"}",
        HEAD ",\"files\":[" ENTRY("../x", "1") "]}",
        HEAD ",\"files\":[" ENTRY("/x", "1") "]}",
        HEAD ",\"files\":[" ENTRY("x", "01") "]}",
        HEAD ",\"files\":[" ENTRY("x", "1000000000000000000000") "]}",
        HEAD ",\"files\":[" ENTRY("x", "1") "," ENTRY("x", "1") "]}",
        HEAD ",\"files\":[" ENTRY("1", "1") "," ENTRY("2", "1") "," ENTRY("3", "1") "," ENTRY(
            "4",
            "1") "," ENTRY("5",
                           "1") "," ENTRY("6",
                                          "1") "," ENTRY("7",
                                                         "1") "," ENTRY("8",
                                                                        "1") "," ENTRY("9",
                                                                                       "1") "]}",
        WORLD("\"sprites\":[" SPRITE("0", "0", "0", "1", "0") "]"),
        WORLD("\"sprites\":[" SPRITE("0", "0", "1", "65536", "0") "]"),
        WORLD("\"sprites\":[" SPRITE("0", "0", "1", "1", "2") "]"),
        WORLD("\"sprites\":[" SPRITE("0", "0", "1", "1", "") "]"),
        WORLD("\"sprites\":[" SPRITE("4294967296", "0", "1", "1", "0") "]"),
        WORLD("\"sprites\":[" SPRITE("1", "0", "8", "1", "0") "," SPRITE("1", "8", "8", "1",
                                                                         "0") "]"),
        WORLD("\"sprites\":[" SPRITE("0", "0", "8", "1", "0") "," SPRITE("1", "7", "8", "1",
                                                                         "0") "]"),
        WORLD("\"merges\":[{\"into\":1,\"from\":[]}]"),
        WORLD("\"merges\":[{\"into\":1,\"from\":[1,]}]"),
        WORLD("\"remaps\":[{\"texture\":1,\"into\":1,\"map\":[1,2,3]}]"),
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(manifest_try(bad[i]) == -1, bad[i]);
    Test_Check(inst_manifest_parse(NULL, &m) == -1, "no text");
}

int main(void) {
    png_sizes();
    png_hostile();
    wav_edges();
    midi_edges();
    zip_writer();
    zip_hostile();
    texture_edges();
    world_edges();
    manifest_edges();
    return 0;
}
