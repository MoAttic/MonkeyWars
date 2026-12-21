/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_sources.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void *guest_pointer(unsigned int word);

enum {
    OP_TRI1 = 0x05, OP_TRI2 = 0x06, OP_QUAD = 0x07, OP_DL = 0xDE, OP_ENDDL = 0xDF,
    MAX_DEPTH = 8, MAX_FILES = 512,
    COUNTED_CALLS = 300000, REPORT_EVERY = 5000, SCAN_COMMANDS = 16384 /* a short match makes some 30000 calls */
};

static uint32_t word_at(const unsigned char *p) {
    uint32_t w;
    memcpy(&w, p, sizeof w); /* the game's command words, in host order */
    return w;
}

/* The KSEG0 word a call target names: a segment address through its segment's base, a direct one as it is. 0 when the
 * segment is not loaded. */
static uint32_t resolve_word(uint32_t target, const uint32_t segments[16]) {
    const uint32_t segment = target >> 24 & 0x0Fu;
    if (target >= 0x80000000u)
        return target;
    if (segment == 0)
        return (target & 0x00FFFFFFu) | 0x80000000u;
    if (!segments[segment])
        return 0;
    return ((segments[segment] & 0x1FFFFFFFu) + (target & 0x00FFFFFFu)) | 0x80000000u;
}

static unsigned long scan(const unsigned char *list, const uint32_t segments[16], R_SourceResolve resolve, void *user,
                          size_t *budget, unsigned depth) {
    unsigned long triangles = 0;
    for (; list && *budget; list += 8) {
        --*budget;
        const uint32_t w0 = word_at(list), w1 = word_at(list + 4);
        switch (w0 >> 24) {
        case OP_TRI1: triangles += 1; break;
        case OP_TRI2:
        case OP_QUAD: triangles += 2; break;
        case OP_ENDDL: return triangles;
        case OP_DL: {
            const uint32_t word = resolve_word(w1, segments);
            const unsigned char *target = word ? resolve(user, word) : NULL;
            const bool branch = (w0 >> 16 & 0xFFu) != 0;
            if (branch) { /* the list goes on there and does not come back */
                if (depth >= MAX_DEPTH)
                    return triangles;
                list = target ? target - 8 : NULL;
                ++depth;
            } else if (target && depth < MAX_DEPTH) {
                triangles += scan(target, segments, resolve, user, budget, depth + 1);
            }
            break;
        }
        default: break;
        }
    }
    return triangles;
}

unsigned long R_SourceListTriangles(const void *list, const uint32_t segments[16], R_SourceResolve resolve, void *user,
                                    size_t max_commands) {
    size_t budget = max_commands;
    return list && resolve ? scan(list, segments, resolve, user, &budget, 0) : 0;
}

/* Guest memory the scan may read: KSEG0 inside the 8 MiB of RDRAM. */
static const void *rdram(void *user, uint32_t word) {
    (void)user;
    return word >= 0x80000000u && word < 0x80800000u ? guest_pointer(word) : NULL;
}

typedef struct {
    const char *file;
    unsigned long calls, direct, called;
} FileCount;

static FileCount files[MAX_FILES];
static size_t file_count;
static uint32_t segments[16];
static unsigned long calls_seen;

static FileCount *file_of(const char *file) {
    for (size_t i = 0; i < file_count; ++i)
        if (files[i].file == file || !strcmp(files[i].file, file))
            return &files[i];
    if (file_count == MAX_FILES)
        return NULL;
    files[file_count] = (FileCount){file, 0, 0, 0};
    return &files[file_count++];
}

static int by_total(const void *a, const void *b) {
    const FileCount *x = a, *y = b;
    const unsigned long tx = x->direct + x->called, ty = y->direct + y->called;
    return tx < ty ? 1 : tx > ty ? -1 : 0;
}

static void report(void) {
    FileCount sorted[MAX_FILES];
    memcpy(sorted, files, file_count * sizeof *files);
    qsort(sorted, file_count, sizeof *sorted, by_total);
    unsigned long total = 0;
    for (size_t i = 0; i < file_count; ++i)
        total += sorted[i].direct + sorted[i].called;
    fprintf(stderr, "r-source: after %lu calls, %lu guest triangle commands from %zu source files\n", calls_seen, total,
            file_count);
    for (size_t i = 0; i < file_count && i < 24; ++i) {
        const char *name = strrchr(sorted[i].file, '/');
        fprintf(stderr, "r-source: %s calls %lu direct %lu called %lu\n", name ? name + 1 : sorted[i].file,
                sorted[i].calls, sorted[i].direct, sorted[i].called);
    }
}

void R_SourceSegment(unsigned int segment, unsigned int base) {
    if (segment < 16)
        segments[segment] = base;
}

void R_SourceCall(unsigned int target, const char *file) {
    if (calls_seen >= COUNTED_CALLS || !file)
        return;
    FileCount *f = file_of(file);
    const uint32_t word = resolve_word(target, segments);
    const void *list = word ? rdram(NULL, word) : NULL;
    if (f) {
        f->calls++;
        f->called += R_SourceListTriangles(list, segments, rdram, NULL, SCAN_COMMANDS);
    }
    if (++calls_seen % REPORT_EVERY == 0)
        report();
}

void R_SourceTriangles(unsigned int count, const char *file) {
    if (calls_seen >= COUNTED_CALLS || !file)
        return;
    FileCount *f = file_of(file);
    if (f)
        f->direct += count;
}

int R_SourceCounts(const char *file, unsigned long *calls, unsigned long *direct, unsigned long *called) {
    for (size_t i = 0; i < file_count; ++i)
        if (!strcmp(files[i].file, file)) {
            *calls = files[i].calls;
            *direct = files[i].direct;
            *called = files[i].called;
            return 1;
        }
    return 0;
}

void R_SourceReset(void) {
    file_count = 0;
    calls_seen = 0;
    memset(segments, 0, sizeof segments);
}
