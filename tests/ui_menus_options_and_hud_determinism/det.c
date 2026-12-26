/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The poisoned fresh runs of det.h. The test links with --wrap=malloc, so every allocation of the
 * slices and of MoTech starts as the fill byte of the run. */
#include "det.h"
#include "../test_text.h"

#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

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

static void run_one(DetScenario scenario, const void *arg, unsigned char fill, Det *out) {
    int fd[2];
    Test_Check(pipe(fd) == 0, "a pipe opens");
    Test_Flush(nullptr);
    const pid_t child = fork();
    Test_Check(child >= 0, "a fresh process starts");
    if (child == 0) {
        (void)close(fd[0]);
        g_fill = fill;
        check_poisoned();
        static Det det;
        det_dirty_stack();
        scenario(&det, arg);
        Test_Check(write(fd[1], &det, sizeof det) == (ssize_t)sizeof det, "the run reports");
        exit(EXIT_SUCCESS);
    }
    (void)close(fd[1]);
    size_t got = 0;
    unsigned char *bytes = (unsigned char *)out;
    while (got < sizeof *out) {
        const ssize_t n = read(fd[0], bytes + got, sizeof *out - got);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    (void)close(fd[0]);
    int status = 0;
    Test_Check(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0,
               "the fresh run ends cleanly");
    Test_Check(got == sizeof *out && out->count > 0 && out->count <= DET_MAX,
               "the run reports its digests");
}

void det_run_poisoned(DetScenario scenario, const void *arg, Det *out) {
    static Det other;
    run_one(scenario, arg, 0xA5, out);
    run_one(scenario, arg, 0x5A, &other);
    Test_Check(out->count == other.count, "both poisoned runs report as many digests");
    for (int i = 0; i < out->count; ++i) {
        if (out->value[i] != other.value[i]) {
            (void)fprintf(stderr, "digest %d: %016llx under 0xA5, %016llx under 0x5A\n", i,
                          (unsigned long long)out->value[i], (unsigned long long)other.value[i]);
            Test_Check(false, "the digests are bit identical across the poisoned runs");
        }
    }
}

void det_check_distinct(const uint64_t *value, int count, const char *what) {
    for (int i = 0; i < count; ++i)
        for (int j = i + 1; j < count; ++j)
            Test_Check(value[i] != value[j], what);
}
