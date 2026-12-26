/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one suite twice, once with 0xA5 and once with 0x5A in every new heap byte and in the stack,
 * and compares the digests the two runs fold. */
#include "harness.h"

#include <malloc.h>
#include <string.h>
#ifdef PACKAGING_UNDER_ASAN
#include <sanitizer/lsan_interface.h>
#endif

static int fill = -1;
static uint64_t digest = 0xcbf29ce484222325ull;

/* The two names the linker's --wrap gives the allocator and its replacement. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *old, size_t size) __asm__("__real_realloc");
void *filled_malloc(size_t size) __asm__("__wrap_malloc");
void *filled_realloc(void *old, size_t size) __asm__("__wrap_realloc");

void *filled_malloc(size_t size) {
    void *block = real_malloc(size);
    if (block && fill >= 0)
        memset(block, fill, malloc_usable_size(block));
    return block;
}

void *filled_realloc(void *old, size_t size) {
    const size_t before = old ? malloc_usable_size(old) : 0;
    uint8_t *block = real_realloc(old, size);
    if (block && fill >= 0) {
        const size_t after = malloc_usable_size(block);
        if (after > before)
            memset(block + before, fill, after - before);
    }
    return block;
}

void png_leak_pause(void) {
#ifdef PACKAGING_UNDER_ASAN
    __lsan_disable();
#endif
}

void png_leak_resume(void) {
#ifdef PACKAGING_UNDER_ASAN
    __lsan_enable();
#endif
}

void fold(const void *bytes, size_t size) {
    const uint8_t *at = bytes;
    for (size_t i = 0; i < size; ++i)
        digest = (digest ^ at[i]) * 0x100000001b3ull;
}

void fold_number(uint64_t value) {
    fold(&value, sizeof value);
}

void fold_text(const char *text) {
    fold_number(strlen(text));
    fold(text, strlen(text));
}

uint8_t *exact_copy(const uint8_t *bytes, size_t size) {
    uint8_t *copy = malloc(size ? size : 1);
    CHECK(copy);
    if (size)
        memcpy(copy, bytes, size);
    return copy;
}

[[gnu::noinline]] void scribble_stack(void) {
    volatile uint8_t below[32768];
    for (size_t i = 0; i < sizeof below; ++i)
        below[i] = (uint8_t)fill;
}

void add(Bytes *out, const void *bytes, size_t size) {
    if (out->size + size > out->capacity) {
        size_t capacity = out->capacity ? out->capacity : 64;
        while (capacity < out->size + size)
            capacity *= 2;
        uint8_t *grown = realloc(out->data, capacity);
        CHECK(grown);
        out->data = grown;
        out->capacity = capacity;
    }
    if (size)
        memcpy(out->data + out->size, bytes, size);
    out->size += size;
}

void add8(Bytes *out, unsigned value) {
    const uint8_t byte = (uint8_t)value;
    add(out, &byte, 1);
}

void add16(Bytes *out, unsigned value) {
    add8(out, value >> 8u);
    add8(out, value);
}

void add32(Bytes *out, uint32_t value) {
    add16(out, value >> 16u);
    add16(out, value & 0xFFFFu);
}

void add_zeros(Bytes *out, size_t size) {
    for (size_t i = 0; i < size; ++i)
        add8(out, 0);
}

void set32(uint8_t *at, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        at[i] = (uint8_t)(value >> (24u - 8u * i));
}

void bytes_free(Bytes *bytes) {
    free(bytes->data);
    *bytes = (Bytes){0};
}

Bytes pack_of(const Bytes *sections, size_t count) {
    Bytes out = {0};
    add32(&out, (uint32_t)count);
    size_t at = 4 * (count + 2);
    for (size_t i = 0; i < count; ++i) {
        add32(&out, (uint32_t)at);
        at += sections[i].size;
    }
    add32(&out, (uint32_t)at);
    for (size_t i = 0; i < count; ++i)
        add(&out, sections[i].data, sections[i].size);
    return out;
}

typedef struct {
    const char *name;
    void (*run)(void);
} Suite;

static const Suite suites[] = {{"midi_cues", suite_midi_cues},
                               {"sound_bank_cuts", suite_sound_bank_cuts},
                               {"sound_bank_flips", suite_sound_bank_flips},
                               {"model_glb", suite_model_glb},
                               {"sprite_texture", suite_sprite_texture},
                               {"text_inbox", suite_text_inbox}};

/* One run: proves the fill reaches new blocks, runs the suite and gives its digest. */
static uint64_t run_suite(const Suite *suite, int byte) {
    fill = byte;
    digest = 0xcbf29ce484222325ull;
    void *volatile block = filled_malloc(64);
    const volatile uint8_t *seen = block;
    CHECK(block && seen[0] == fill && seen[63] == fill);
    free(block);
    scribble_stack();
    suite->run();
    return digest;
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    const Suite *suite = nullptr;
    for (size_t i = 0; i < sizeof suites / sizeof *suites; ++i)
        if (!strcmp(suites[i].name, argv[1]))
            suite = &suites[i];
    CHECK(suite);
    const uint64_t first = run_suite(suite, 0xA5);
    const uint64_t second = run_suite(suite, 0x5A);
    if (first != second) {
        (void)fprintf(stderr, "%s: digests differ: %016llx %016llx\n", suite->name,
                      (unsigned long long)first, (unsigned long long)second);
        return 1;
    }
    CHECK(printf("%s %016llx\n", suite->name, (unsigned long long)first) > 0);
    return 0;
}
