/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 4 byte guest word mapping of a test arena. The game code reaches guest memory only through these two calls on the
   64 bit build. Region 0 is the arena. Any further region is a global the test lends to the game code, such as a text
   buffer whose word the game passes on. */
#include <assert.h>
#include <stddef.h>

enum { GUEST_BASE = 0x1000, REGION_SPAN = 0x100000, MAX_REGIONS = 8 };

static struct {
    char *base;
    size_t size;
} regions[MAX_REGIONS];
static int region_count;

void test_guest_arena(void *base, size_t size) {
    regions[0].base = base;
    regions[0].size = size;
    region_count = 1;
}

void test_guest_region(void *base, size_t size) {
    assert(region_count > 0 && region_count < MAX_REGIONS);
    regions[region_count].base = base;
    regions[region_count].size = size;
    ++region_count;
}

void *guest_pointer(unsigned int word) {
    unsigned int index;
    if (word == 0) return 0;
    assert(word >= GUEST_BASE);
    index = (word - GUEST_BASE) / REGION_SPAN;
    assert(index < (unsigned int)region_count);
    assert((word - GUEST_BASE) % REGION_SPAN < regions[index].size);
    return regions[index].base + (word - GUEST_BASE) % REGION_SPAN;
}

unsigned int test_guest_word(const void *host) {
    int index;
    if (host == 0) return 0;
    for (index = 0; index < region_count; ++index) {
        const char *byte = (const char *)host;
        if (byte >= regions[index].base && (size_t)(byte - regions[index].base) < regions[index].size)
            return (unsigned int)(byte - regions[index].base) + GUEST_BASE + (unsigned int)index * REGION_SPAN;
    }
    assert(!"host pointer outside every guest region");
    return 0;
}

/* A callback token is the guest word of the object it stands for. */
void (*test_guest_callback(unsigned int token))(void) { return (void (*)(void))guest_pointer(token); }

/* The names the game code calls, kept until the guest word API is renamed. */
unsigned int n64c_guest_word(const void *host) { return test_guest_word(host); }
void (*n64c_callback_resolve(unsigned int token))(void) { return test_guest_callback(token); }
