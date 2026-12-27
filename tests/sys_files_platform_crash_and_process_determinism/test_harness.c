/* SPDX-License-Identifier: GPL-3.0-or-later */
/* One scenario in a process of its own. It fills SDL's heap and its dead stack with a poison byte,
 * runs the scenario twice in an empty folder and writes the digest of the first pass. The second
 * pass must leave no more open descriptors and no more live SDL allocations than the first.
 * LeakSanitizer checks the rest when the process exits. */
#include "test_harness.h"
#include "../test_fresh.h"
#include "../test_text.h"
#include "test_check.h"

#include <SDL3/SDL.h>

#include <dirent.h>
#include <inttypes.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const uint32_t test_rates[RATE_COUNT] = {37, 60, 144, 984};

static unsigned char poison_byte;
static atomic_long live_blocks;

static void *SDLCALL poisoned_malloc(size_t size) {
    void *memory = malloc(size);
    if (memory) {
        memset(memory, poison_byte, size);
        atomic_fetch_add(&live_blocks, 1);
    }
    return memory;
}

static void *SDLCALL counted_calloc(size_t count, size_t size) {
    void *memory = calloc(count, size);
    if (memory)
        atomic_fetch_add(&live_blocks, 1);
    return memory;
}

static void *SDLCALL counted_realloc(void *old, size_t size) {
    void *memory = realloc(old, size);
    if (memory && !old)
        atomic_fetch_add(&live_blocks, 1);
    return memory;
}

static void SDLCALL counted_free(void *memory) {
    if (memory)
        atomic_fetch_sub(&live_blocks, 1);
    free(memory);
}

void Digest_Bytes(Run *run, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; ++i)
        run->digest = (run->digest ^ at[i]) * UINT64_C(1099511628211);
}

void Digest_Number(Run *run, uint64_t number) {
    for (unsigned shift = 0; shift < 64; shift += 8) {
        const unsigned char byte = (unsigned char)(number >> shift);
        Digest_Bytes(run, &byte, 1);
    }
}

void Digest_Text(Run *run, const char *text) {
    const size_t length = text ? strlen(text) : 0;
    Digest_Number(run, text ? length : UINT64_MAX);
    if (length)
        Digest_Bytes(run, text, length);
}

void Test_Env(const char *name, const char *value) {
    SDL_Environment *environment = SDL_GetEnvironment();
    if (value)
        Test_Check(setenv(name, value, 1) == 0 &&
                       SDL_SetEnvironmentVariable(environment, name, value, true),
                   name);
    else
        Test_Check(unsetenv(name) == 0 && SDL_UnsetEnvironmentVariable(environment, name), name);
}

[[gnu::noinline]] static void poison_stack(unsigned char byte) {
    volatile unsigned char frame[64 * 1024];
    for (size_t i = 0; i < sizeof frame; ++i)
        frame[i] = byte;
}

static size_t open_descriptors(void) {
    DIR *folder = opendir("/proc/self/fd");
    Test_Check(folder != NULL, "the descriptor list opens");
    size_t count = 0;
    while (readdir(folder))
        ++count;
    Test_Check(closedir(folder) == 0, "the descriptor list closes");
    return count;
}

void Harness_Run(const char *name, void (*scenario)(Run *run), unsigned char byte,
                 const char *answer) {
    char folder[64], again[sizeof folder + 3];
    Test_Text(folder, sizeof folder, "sys-determinism-%s-XXXXXX", name);
    Test_Check(mkdtemp(folder) != NULL, "an empty folder");
    alarm(8);
    poison_byte = byte;
    Test_Check(
        SDL_SetMemoryFunctions(poisoned_malloc, counted_calloc, counted_realloc, counted_free),
        "SDL takes the poisoned heap");
    unsigned char expected[64];
    memset(expected, byte, sizeof expected);
    void *probe = SDL_malloc(sizeof expected);
    Test_Check(probe && !memcmp(probe, expected, sizeof expected), "a fresh block is poisoned");
    SDL_free(probe);
    Test_Check(chdir(folder) == 0, "the empty folder is entered");

    Run run = {.digest = UINT64_C(14695981039346656037), .poison = byte, .first = true};
    const size_t before = open_descriptors();
    poison_stack(byte);
    scenario(&run);
    const uint64_t digest = run.digest;
    Test_Check(open_descriptors() == before, "the first pass leaves no descriptor open");
    const long settled = atomic_load(&live_blocks);
    run.first = false;
    poison_stack(byte);
    scenario(&run);
    Test_Check(open_descriptors() == before, "the second pass leaves no descriptor open");
    Test_Check(atomic_load(&live_blocks) <= settled, "the second pass keeps no SDL allocation");

    Test_Text(again, sizeof again, "../%s", folder);
    Test_Check(rmdir(again) == 0, "the scenario left its folder empty");
    Test_FreshWrite(answer, &digest, sizeof digest);
    /* The leak check runs when main returns. */
}

void Harness_Check(const char *name, const char *first, const char *second) {
    uint64_t digests[2] = {0};
    Test_FreshRead(first, &digests[0], sizeof digests[0]);
    Test_FreshRead(second, &digests[1], sizeof digests[1]);
    Test_Check(digests[0] == digests[1], "both poisoned runs give the same digest");
    (void)printf("%s digest %016" PRIx64 "\n", name, digests[0]);
}
