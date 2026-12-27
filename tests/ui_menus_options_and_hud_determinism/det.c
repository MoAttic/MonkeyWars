/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The poisoned runs of det.h. The test links with --wrap=malloc, so every allocation of the
 * slices and of MoTech starts as the fill byte of the run. */
#include "det.h"
#include "../test_fresh.h"
#include "../test_text.h"

#include <stdlib.h>

static unsigned char g_fill;

/* The names --wrap links: the allocator it replaced and the one that takes its place. */
void *det_real_malloc(size_t size) __asm__("__real_malloc");
void *det_wrap_malloc(size_t size) __asm__("__wrap_malloc");

void *det_wrap_malloc(size_t size) {
    void *p = det_real_malloc(size);
    if (p && g_fill)
        memset(p, g_fill, size);
    return p;
}

unsigned char det_fill(void) {
    return g_fill;
}

__attribute__((noinline)) void det_dirty_stack(void) {
    /* Called through a volatile pointer, so the fill is not removed as a dead store. */
    void *(*volatile fill)(void *, int, size_t) = memset;
    unsigned char scratch[96 * 1024];
    (void)fill(scratch, g_fill, sizeof scratch);
}

/** Proves the allocator hook is in force, so a run never passes for want of poison. */
static void check_poisoned(void) {
    void *(*volatile allocate)(size_t) = malloc;
    unsigned char *p = allocate(64);
    unsigned char want[64];
    memset(want, g_fill, sizeof want);
    Test_Check(p && memcmp(p, want, sizeof want) == 0, "a fresh allocation holds the fill byte");
    free(p);
}

static const DetPart *part_of(const char *name, const DetPart *parts, int count) {
    for (int i = 0; i < count; ++i)
        if (strcmp(parts[i].name, name) == 0)
            return &parts[i];
    Test_Check(false, "name a part of the program");
    return nullptr;
}

static int number_below(const char *word, int limit) {
    char *end = nullptr;
    const long number = strtol(word, &end, 10);
    Test_Check(end != word && *end == '\0' && number >= 0 && number < limit, "a run of the part");
    return (int)number;
}

static void run_path(char *path, size_t size, const char *folder, const char *part, int at,
                     int fill) {
    Test_Text(path, size, "%s/%s.%d.%d", folder, part, at, fill);
}

static void check_report(const Det *run) {
    Test_Check(run->count > 0 && run->count <= DET_MAX, "the run reports its digests");
}

static void check_pair(const Det *out, const Det *other) {
    check_report(out);
    check_report(other);
    Test_Check(out->count == other->count, "both poisoned runs report as many digests");
    for (int i = 0; i < out->count; ++i) {
        if (out->value[i] != other->value[i]) {
            (void)fprintf(stderr, "digest %d: %016llx under 0xA5, %016llx under 0x5A\n", i,
                          (unsigned long long)out->value[i], (unsigned long long)other->value[i]);
            Test_Check(false, "the digests are bit identical across the poisoned runs");
        }
    }
}

int det_main(int argc, char **argv, const DetPart *parts, int count) {
    static const unsigned char fills[] = {0xA5, 0x5A};
    char path[4096];
    if (argc == 6 && strcmp(argv[1], "run") == 0) {
        const DetPart *part = part_of(argv[2], parts, count);
        const int at = number_below(argv[3], part->count);
        const int fill = number_below(argv[4], 2);
        g_fill = fills[fill];
        check_poisoned();
        static Det det;
        det_dirty_stack();
        part->cases[at].scenario(&det, part->cases[at].arg);
        check_report(&det);
        run_path(path, sizeof path, argv[5], part->name, at, fill);
        Test_FreshWrite(path, &det, sizeof det);
        return 0;
    }
    Test_Check(argc == 4 && strcmp(argv[1], "check") == 0, "name a run or check");
    const DetPart *part = part_of(argv[2], parts, count);
    Test_Check(part->count > 0 && part->count <= DET_CASES_MAX, "a part holds its cases");
    static Det runs[DET_CASES_MAX];
    for (int at = 0; at < part->count; ++at) {
        static Det other;
        run_path(path, sizeof path, argv[3], part->name, at, 0);
        Test_FreshRead(path, &runs[at], sizeof runs[at]);
        run_path(path, sizeof path, argv[3], part->name, at, 1);
        Test_FreshRead(path, &other, sizeof other);
        check_pair(&runs[at], &other);
    }
    part->check(runs);
    return 0;
}

void det_check_distinct(const uint64_t *value, int count, const char *what) {
    for (int i = 0; i < count; ++i)
        for (int j = i + 1; j < count; ++j)
            Test_Check(value[i] != value[j], what);
}
