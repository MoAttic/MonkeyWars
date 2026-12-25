/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one suite in two fresh processes, one with 0xA5 and one with 0x5A in every new heap byte,
 * and compares the digests they fold. A sanitizer report or a leak makes a run exit nonzero. */
#include "harness.h"

#include <malloc.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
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

/* One run: proves the fill reaches new blocks, runs the suite and prints its digest. */
static int run_suite(const Suite *suite) {
    void *volatile block = filled_malloc(64);
    const volatile uint8_t *seen = block;
    CHECK(block && seen[0] == fill && seen[63] == fill);
    free(block);
    alarm(20); /* a read that blocks on a FIFO ends the run */
    scribble_stack();
    suite->run();
    CHECK(printf("%016llx\n", (unsigned long long)digest) == 17);
    return 0;
}

static void fresh_run(const char *suite, const char *byte, char out[32]) {
    int ends[2];
    CHECK(!pipe(ends));
    const pid_t child = fork();
    CHECK(child >= 0);
    if (!child) {
        if (dup2(ends[1], STDOUT_FILENO) < 0)
            _exit(126);
        close(ends[0]);
        close(ends[1]);
        execl("/proc/self/exe", "determinism", suite, byte, (char *)nullptr);
        _exit(127);
    }
    close(ends[1]);
    size_t got = 0;
    for (;;) {
        const ssize_t n = read(ends[0], out + got, 31 - got);
        if (n <= 0)
            break;
        got += (size_t)n;
    }
    out[got] = 0;
    close(ends[0]);
    int status = 0;
    CHECK(waitpid(child, &status, 0) == child);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
    CHECK(got == 17);
}

int main(int argc, char **argv) {
    CHECK(argc >= 2);
    const Suite *suite = nullptr;
    for (size_t i = 0; i < sizeof suites / sizeof *suites; ++i)
        if (!strcmp(suites[i].name, argv[1]))
            suite = &suites[i];
    CHECK(suite);
    if (argc == 3) {
        fill = (int)strtol(argv[2], nullptr, 16);
        return run_suite(suite);
    }
    char first[32], second[32];
    fresh_run(suite->name, "a5", first);
    fresh_run(suite->name, "5a", second);
    if (strcmp(first, second) != 0) {
        (void)fprintf(stderr, "%s: digests differ: %s %s", suite->name, first, second);
        return 1;
    }
    CHECK(printf("%s %s", suite->name, first) > 0);
    return 0;
}
