/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared parts of the determinism suites: an FNV-1a digest fed field by field (never raw
 * padding), and a runner that repeats a scenario after filling heap and stack with a different byte
 * each time and requires one digest. */
#ifndef DETERMINISM_DIGEST_H
#define DETERMINISM_DIGEST_H
#include "test_check.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint64_t hash;
    uint64_t fed; /* bytes taken, so a scenario that stopped feeding is seen */
} Digest;

static inline void digest_bytes(Digest *d, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i) {
        d->hash ^= bytes[i];
        d->hash *= UINT64_C(1099511628211);
    }
    d->fed += size;
}

static inline void digest_u64(Digest *d, uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8) {
        const unsigned char byte = (unsigned char)(value >> shift);
        digest_bytes(d, &byte, 1);
    }
}

static inline void digest_double(Digest *d, double value) {
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    digest_u64(d, bits);
}

/* The length goes in first, so two neighbours cannot trade bytes. */
static inline void digest_str(Digest *d, const char *text) {
    const size_t length = text ? strlen(text) : 0;
    digest_u64(d, text ? length : UINT64_MAX);
    if (length)
        digest_bytes(d, text, length);
}

/* The whole content of a stream from its start. */
static inline void digest_stream(Digest *d, FILE *stream) {
    Test_Check(fflush(stream) == 0 && fseek(stream, 0, SEEK_SET) == 0, "rewind a report stream");
    char chunk[512];
    for (size_t got; (got = fread(chunk, 1, sizeof chunk, stream)) > 0;)
        digest_bytes(d, chunk, got);
}

[[gnu::noinline]] static void poison_stack(unsigned char byte) {
    volatile unsigned char area[64 * 1024];
    for (size_t i = 0; i < sizeof area; ++i)
        area[i] = byte;
}

/* Leaves freed heap blocks of many sizes full of the byte, for the next allocations to reuse. */
static inline void poison_heap(unsigned char byte) {
    enum { BLOCKS = 96 };
    void *blocks[BLOCKS];
    for (size_t i = 0; i < BLOCKS; ++i) {
        const size_t size = (size_t)16 << (i % 12);
        blocks[i] = malloc(size);
        Test_Check(blocks[i] != nullptr, "poison block");
        memset(blocks[i], byte, size);
    }
    for (size_t i = 0; i < BLOCKS; ++i)
        free(blocks[i]);
}

typedef void (*Scenario)(Digest *d, unsigned run);

/* Runs the scenario once for each poison byte. Every run is fresh and must give the digest of the
 * first. */
static inline void require_repeatable(const char *name, Scenario scenario) {
    static const unsigned char poison[] = {0x00, 0xA5, 0xFF, 0x5A};
    Digest first = {0};
    for (unsigned run = 0; run < sizeof poison; ++run) {
        Digest d = {UINT64_C(14695981039346656037), 0};
        poison_heap(poison[run]);
        poison_stack(poison[run]);
        scenario(&d, run);
        Test_Check(d.fed > 0, name);
        if (run == 0) {
            first = d;
        } else if (d.hash != first.hash || d.fed != first.fed) {
            (void)fprintf(stderr,
                          "%s: run %u gave %016" PRIx64 " over %" PRIu64
                          " bytes, run 0 gave %016" PRIx64 " over %" PRIu64 "\n",
                          name, run, d.hash, d.fed, first.hash, first.fed);
            Test_Check(false, name);
        }
    }
}

/* Screen sizes and picture rates the suites sweep. */
typedef struct {
    int width, height;
} ScreenSize;
static const ScreenSize screen_sizes[] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
static const unsigned picture_rates[] = {1, 37, 60, 984};
enum {
    SCREEN_SIZES = sizeof screen_sizes / sizeof screen_sizes[0],
    PICTURE_RATES = sizeof picture_rates / sizeof picture_rates[0],
};

#endif
