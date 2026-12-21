/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 4 byte guest word mapping of a test arena. The game code reaches guest memory only through these two calls on the
   64 bit build. */
#include <assert.h>
#include <stddef.h>

enum { GUEST_BASE = 0x1000 };

static char *arena_base;
static size_t arena_size;

void test_guest_arena(void *base, size_t size) {
    arena_base = base;
    arena_size = size;
}

void *guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < arena_size);
    return arena_base + (word - GUEST_BASE);
}

unsigned int test_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= arena_base && (size_t)((const char *)host - arena_base) < arena_size);
    return (unsigned int)((const char *)host - arena_base) + GUEST_BASE;
}

/* The name the game code calls, kept until the guest word API is renamed. */
unsigned int n64c_guest_word(const void *host) { return test_guest_word(host); }
