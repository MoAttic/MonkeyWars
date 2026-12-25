/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Runs one part of the text suite, or all of them twice over different memory fills and compares
 * every produced byte. */
#include "suite.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { TRANSCRIPT_BYTES = 1048576, STACK_BYTES = 65536 };

typedef struct Transcript {
    unsigned char bytes[TRANSCRIPT_BYTES];
    size_t size;
} Transcript;

unsigned char suite_fill = 0xA5;

static Transcript transcripts[2];
static Transcript *current = &transcripts[0];

/* The two ends of the linker's --wrap=malloc, named through labels so the code declares no reserved
 * name. */
void *real_malloc(size_t size) __asm__("__real_malloc");
void *filled_malloc(size_t size) __asm__("__wrap_malloc");

static size_t filled_blocks;

void *filled_malloc(size_t size) {
    ++filled_blocks;
    void *block = real_malloc(size);
    if (block)
        memset(block, suite_fill, size);
    return block;
}

static void append(const void *bytes, size_t size) {
    Test_Check(size <= TRANSCRIPT_BYTES - current->size, "the transcript has room");
    if (size)
        memcpy(current->bytes + current->size, bytes, size);
    current->size += size;
}

void Suite_Record(const void *bytes, size_t size) {
    const uint64_t length = size;
    append(&length, sizeof length);
    append(bytes, size);
}

void Suite_Note(const char *text) {
    if (text)
        Suite_Record(text, strlen(text));
    else
        Suite_Number(-1);
}

void Suite_Number(long long number) {
    Suite_Record(&number, sizeof number);
}

void Suite_Poison(void *buffer, size_t size) {
    memset(buffer, suite_fill, size);
}

void Suite_Untouched(const void *buffer, size_t offset, size_t size, const char *description) {
    const unsigned char *bytes = buffer;
    for (size_t i = offset; i < size; ++i)
        Test_Check(bytes[i] == suite_fill, description);
}

/* Leaves the fill byte in the stack the next calls reuse. */
[[gnu::noinline]] static void poison_stack(void) {
    volatile unsigned char scratch[STACK_BYTES];
    for (size_t i = 0; i < sizeof scratch; ++i)
        scratch[i] = suite_fill;
}

static void run_all(unsigned char fill, Transcript *into) {
    suite_fill = fill;
    current = into;
    void *(*volatile allocate)(size_t) = malloc;
    const size_t before = filled_blocks;
    free(allocate(64));
    Test_Check(filled_blocks > before, "fresh heap blocks pass through the fill");
    poison_stack();
    Suite_Strings();
    poison_stack();
    Suite_Config();
    poison_stack();
    Suite_Paths();
}

static void check_determinism(void) {
    run_all(0xA5, &transcripts[0]);
    run_all(0x5A, &transcripts[1]);
    Test_Check(transcripts[0].size > 0, "the runs produced output");
    Test_Check(transcripts[0].size == transcripts[1].size,
               "both fills give the same output length");
    Test_Check(!memcmp(transcripts[0].bytes, transcripts[1].bytes, transcripts[0].size),
               "both fills give the same output bytes");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "one part is named");
    if (!strcmp(argv[1], "strings"))
        Suite_Strings();
    else if (!strcmp(argv[1], "config"))
        Suite_Config();
    else if (!strcmp(argv[1], "paths"))
        Suite_Paths();
    else if (!strcmp(argv[1], "determinism"))
        check_determinism();
    else
        Test_Check(false, "the part is strings, config, paths or determinism");
    SDL_Quit();
    return 0;
}
