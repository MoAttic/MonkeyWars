/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The harness of the input determinism suite. Every run is a forked child, so the static
 * state of the plugin is that of a new process, and the child fills its stack and its heap with the
 * poison byte before it starts.
 */
#include "det_support.h"

#include <malloc.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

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

/** One child and the pipe its result comes back on. */
typedef struct Child {
    pid_t pid;
    int fd;
} Child;

/**
 * Starts one run in a new process.
 * @param scenario The run.
 * @param run Its parameters.
 * @return The child.
 */
static Child spawn(DetScenario scenario, DetRun run) {
    int ends[2];
    TEST_CHECK(pipe(ends) == 0);
    TEST_CHECK(fflush(nullptr) == 0);
    const pid_t pid = fork();
    TEST_CHECK(pid >= 0);
    if (pid == 0) {
        (void)close(ends[0]);
        poison_memory(run.poison);
        const DetResult result = scenario(&run);
        TEST_CHECK(write(ends[1], &result, sizeof result) == (ssize_t)sizeof result);
        (void)close(ends[1]);
        exit(EXIT_SUCCESS);
    }
    (void)close(ends[1]);
    return (Child){pid, ends[0]};
}

/**
 * Takes the result of a child and requires a clean exit.
 * @param child The child.
 * @return Its result.
 */
static DetResult collect(Child child) {
    DetResult result = {0};
    const ssize_t got = read(child.fd, &result, sizeof result);
    (void)close(child.fd);
    int status = 0;
    TEST_CHECK(waitpid(child.pid, &status, 0) == child.pid);
    TEST_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == EXIT_SUCCESS);
    TEST_CHECK(got == (ssize_t)sizeof result);
    return result;
}

void Det_Matrix(DetScenario scenario, unsigned variants) {
    TEST_CHECK(variants >= 2 && variants <= VARIANTS_MAX);
    Child children[RATE_COUNT][VARIANTS_MAX][POISON_COUNT];
    for (unsigned r = 0; r < RATE_COUNT; ++r)
        for (unsigned v = 0; v < variants; ++v)
            for (unsigned p = 0; p < POISON_COUNT; ++p)
                children[r][v][p] = spawn(scenario, (DetRun){rates[r], v, poisons[p]});
    DetResult results[RATE_COUNT][VARIANTS_MAX];
    for (unsigned r = 0; r < RATE_COUNT; ++r)
        for (unsigned v = 0; v < variants; ++v) {
            const DetResult first = collect(children[r][v][0]);
            const DetResult second = collect(children[r][v][1]);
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
            Det_U64(hash, IN_MenuDown(player, target));
    }
}
