/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The harness of the input determinism suite. Every run is a CTest entry, so the static
 * state of the plugin is that of a new process, and the run fills its stack and its heap with the
 * poison byte before it starts.
 */
#include "det_support.h"

#include <malloc.h>
#include <string.h>

#include "../test_fresh.h"

#include "in_actions.h"
#include "in_life.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "motech/cvar.h"
#include "motech/status.h"

enum {
    RATE_COUNT = 4,
    POISON_COUNT = 2,
    VARIANTS_MAX = 4,
    STACK_BYTES = 1u << 18u,
    HEAP_BLOCKS = 64
};

static const unsigned rates[RATE_COUNT] = {37, 60, 144, 984};
static const uint8_t poisons[POISON_COUNT] = {0xA5, 0x5A};

DetHash Det_Start(void) {
    return (DetHash){14695981039346656037ull};
}

void Det_Bytes(DetHash *hash, const void *data, size_t size) {
    const uint8_t *bytes = data;
    for (size_t i = 0; i < size; ++i)
        hash->value = (hash->value ^ bytes[i]) * 1099511628211ull;
}

void Det_U64(DetHash *hash, uint64_t value) {
    Det_Bytes(hash, &value, sizeof value);
}

void Det_F32(DetHash *hash, float value) {
    uint32_t bits = 0;
    static_assert(sizeof bits == sizeof value, "a float is 32 bits");
    memcpy(&bits, &value, sizeof bits);
    Det_U64(hash, bits);
}

void Det_Text(DetHash *hash, const char *text) {
    Det_Bytes(hash, text, strlen(text) + 1);
}

/**
 * Fills the stack below the caller and freed heap blocks with the poison byte.
 * @param poison The byte.
 */
[[gnu::noinline]] static void poison_memory(uint8_t poison) {
    volatile uint8_t stack[STACK_BYTES];
    for (size_t i = 0; i < STACK_BYTES; ++i)
        stack[i] = poison;
    /* glibc fills later allocations too. The sanitizer allocator ignores the request. */
    (void)mallopt(M_PERTURB, poison);
    void *blocks[HEAP_BLOCKS];
    for (size_t i = 0; i < HEAP_BLOCKS; ++i) {
        const size_t size = 16u << (i % 10u);
        blocks[i] = malloc(size);
        TEST_CHECK(blocks[i] != nullptr);
        memset(blocks[i], poison, size);
    }
    for (size_t i = 0; i < HEAP_BLOCKS; ++i)
        free(blocks[i]);
}

/**
 * Names the file of one run.
 */
static void run_path(char *path, size_t size, const char *folder, unsigned rate, unsigned variant,
                     unsigned poison) {
    const int length = snprintf(path, size, "%s/%u.%u.%u", folder, rate, variant, poison);
    TEST_CHECK(length > 0 && (size_t)length < size);
}

/**
 * Takes the result one run wrote.
 */
static DetResult result_of(const char *folder, unsigned rate, unsigned variant, unsigned poison) {
    char path[1024];
    run_path(path, sizeof path, folder, rate, variant, poison);
    DetResult result = {0};
    Test_FreshRead(path, &result, sizeof result);
    return result;
}

/**
 * Checks the results of every run of the matrix.
 */
static void check_matrix(const char *folder, unsigned variants) {
    DetResult results[RATE_COUNT][VARIANTS_MAX];
    for (unsigned r = 0; r < RATE_COUNT; ++r)
        for (unsigned v = 0; v < variants; ++v) {
            const DetResult first = result_of(folder, r, v, 0);
            const DetResult second = result_of(folder, r, v, 1);
            if (first.trace != second.trace || first.state != second.state) {
                (void)fprintf(stderr, "FAIL poisoned runs differ at %u Hz, variant %u\n", rates[r],
                              v);
                exit(EXIT_FAILURE);
            }
            results[r][v] = first;
        }
    for (unsigned r = 0; r < RATE_COUNT; ++r)
        for (unsigned v = 0; v < variants; ++v) {
            TEST_CHECK(results[r][v].state == results[0][v].state);
            for (unsigned other = 0; other < v; ++other)
                TEST_CHECK(results[r][v].trace != results[r][other].trace);
        }
}

/**
 * Reads a number below a bound from an argument.
 */
static unsigned index_of(const char *word, unsigned bound) {
    char *end = nullptr;
    const unsigned long value = strtoul(word, &end, 10);
    TEST_CHECK(end != word && *end == '\0' && value < bound);
    return (unsigned)value;
}

int main(int argc, char **argv) {
    const unsigned variants = det_suite.variants;
    TEST_CHECK(variants >= 2 && variants <= VARIANTS_MAX);
    if (argc == 3 && strcmp(argv[1], "check") == 0) {
        check_matrix(argv[2], variants);
        return EXIT_SUCCESS;
    }
    TEST_CHECK(argc == 6 && strcmp(argv[1], "run") == 0);
    const unsigned rate = index_of(argv[2], RATE_COUNT);
    const unsigned variant = index_of(argv[3], variants);
    const unsigned poison = index_of(argv[4], POISON_COUNT);
    const DetRun run = {rates[rate], variant, poisons[poison]};
    poison_memory(run.poison);
    const DetResult result = det_suite.scenario(&run);
    char path[1024];
    run_path(path, sizeof path, argv[5], rate, variant, poison);
    Test_FreshWrite(path, &result, sizeof result);
    return EXIT_SUCCESS;
}

unsigned Det_Frames(unsigned hz, unsigned milliseconds) {
    return (unsigned)(((uint64_t)hz * milliseconds) / 1000u);
}

const DetStep *Det_Due(const DetStep *steps, size_t count, size_t *next, unsigned hz,
                       unsigned frame) {
    if (*next >= count || (uint64_t)steps[*next].at_ms * hz > (uint64_t)frame * 1000u)
        return nullptr;
    return &steps[(*next)++];
}

void Det_PluginStart(void) {
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT);
}

void Det_PluginStop(void) {
    IN_Shutdown();
    InTest_Destroy();
}

void Det_Cvar(const char *name, const char *value) {
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, value) == MOTECH_OK);
}

unsigned Det_Frame(DetHash *hash) {
    const MoTechInputApi *api = IN_InputApi();
    MoTechInputEvent event;
    unsigned count = 0;
    while (api->poll(api->self, &event) == 1) {
        Det_U64(hash, event.type);
        Det_U64(hash, event.device);
        Det_U64(hash, event.code);
        Det_F32(hash, event.value);
        Det_F32(hash, event.dx);
        Det_F32(hash, event.dy);
        ++count;
    }
    return count;
}

void Det_Pads(DetHash *hash, uint8_t poison) {
    for (int player = 0; player < IN_PLAYERS; ++player) {
        IN_PadFrame frame;
        memset(&frame, poison, sizeof frame);
        TEST_CHECK(IN_PadRead(player, &frame) == MOTECH_OK);
        Det_U64(hash, frame.buttons);
        Det_U64(hash, (uint8_t)frame.stick_x);
        Det_U64(hash, (uint8_t)frame.stick_y);
        Det_U64(hash, frame.connected);
        Det_U64(hash, IN_ConsumeMenuEdges(player));
        for (int target = 0; target < IN_MENU_COUNT; ++target)
            Det_U64(hash, (IN_MenuHeld(player) >> (unsigned)target) & 1u);
    }
}
