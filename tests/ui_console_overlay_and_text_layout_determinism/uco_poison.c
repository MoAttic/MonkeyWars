/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The link wraps malloc and realloc (--wrap), so every allocation of the units under test starts as
 * the poison byte. */
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "uco_support.h"
#include "../test_text.h"

static int g_fill = -1;

void *uco_real_malloc(size_t size) __asm__("__real_malloc");
void *uco_real_realloc(void *old, size_t size) __asm__("__real_realloc");
void *uco_wrap_malloc(size_t size) __asm__("__wrap_malloc");
void *uco_wrap_realloc(void *old, size_t size) __asm__("__wrap_realloc");

void *uco_wrap_malloc(size_t size) {
    void *p = uco_real_malloc(size);
    if (p && g_fill >= 0)
        memset(p, g_fill, malloc_usable_size(p));
    return p;
}

void *uco_wrap_realloc(void *old, size_t size) {
    const size_t before = old ? malloc_usable_size(old) : 0;
    unsigned char *p = uco_real_realloc(old, size);
    if (p && g_fill >= 0) {
        const size_t after = malloc_usable_size(p);
        if (after > before)
            memset(p + before, g_fill, after - before);
    }
    return p;
}

/* Leaves the poison byte in the stack frames the scenario is about to reuse. */
[[gnu::noinline]] static void poison_stack(unsigned char fill) {
    enum { STACK_BYTES = 131072 };
    volatile unsigned char frame[STACK_BYTES];
    for (size_t i = 0; i < sizeof frame; ++i)
        frame[i] = fill;
}

static void child_run(unsigned char fill, uint64_t (*scenario)(void), int out) {
    g_fill = fill;
    /* Called through a volatile pointer, so the compiler cannot reason about what a new block
     * holds. */
    void *(*volatile allocate)(size_t) = malloc;
    unsigned char *probe = allocate(64);
    unsigned char want[64];
    memset(want, fill, sizeof want);
    Test_Check(probe && memcmp(probe, want, sizeof want) == 0, "a new allocation holds the poison");
    free(probe);
    poison_stack(fill);
    const uint64_t digest = scenario();
    Test_Check(write(out, &digest, sizeof digest) == (ssize_t)sizeof digest,
               "the child reports its digest");
    close(out);
    exit(EXIT_SUCCESS);
}

uint64_t uco_poisoned_run(unsigned char fill, uint64_t (*scenario)(void)) {
    int ends[2];
    Test_Check(pipe(ends) == 0, "a pipe opens");
    Test_Flush(nullptr);
    const pid_t child = fork();
    Test_Check(child >= 0, "the fresh process starts");
    if (child == 0) {
        close(ends[0]);
        child_run(fill, scenario, ends[1]);
    }
    close(ends[1]);
    uint64_t digest = 0;
    const ssize_t got = read(ends[0], &digest, sizeof digest);
    close(ends[0]);
    int status = 0;
    /* A wait status of zero is a normal exit with code zero. */
    Test_Check(waitpid(child, &status, 0) == child && status == 0,
               "the poisoned run ends clean, with no sanitizer report and no leak");
    Test_Check(got == (ssize_t)sizeof digest, "the poisoned run reported a digest");
    return digest;
}
