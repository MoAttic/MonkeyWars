/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The link wraps malloc and realloc (--wrap), so every allocation of the units under test starts as
 * the poison byte. */
#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include "../test_fresh.h"
#include "../test_text.h"
#include "uco_support.h"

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

void uco_poisoned_run(unsigned char fill, uint64_t (*scenario)(void), const char *path) {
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
    Test_FreshWrite(path, &digest, sizeof digest);
}

uint64_t uco_same_digest(const char *first, const char *second, const char *what) {
    uint64_t digests[2] = {0};
    Test_FreshRead(first, &digests[0], sizeof digests[0]);
    Test_FreshRead(second, &digests[1], sizeof digests[1]);
    Test_Check(digests[0] == digests[1], what);
    return digests[0];
}
