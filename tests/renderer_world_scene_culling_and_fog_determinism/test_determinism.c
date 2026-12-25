/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The determinism matrix at one resolution, given on the command line: every tick rate and 1 to 4
 * players, each drawn by two renderers built from nothing whose heap and stack memory were filled
 * with 0xA5 and with 0x5A. The two lists must match bit for bit, and every other input must give
 * another list. The link wraps malloc and realloc to do the fill. */
#include "scene.h"

#include <malloc.h>

static unsigned char poison;
static size_t poisoned;

void *real_malloc(size_t size) __asm__("__real_malloc");
void *real_realloc(void *memory, size_t size) __asm__("__real_realloc");
void *poison_malloc(size_t size) __asm__("__wrap_malloc");
void *poison_realloc(void *memory, size_t size) __asm__("__wrap_realloc");

void *poison_malloc(size_t size) {
    void *memory = real_malloc(size);
    if (memory && poison) {
        memset(memory, poison, size);
        ++poisoned;
    }
    return memory;
}

void *poison_realloc(void *memory, size_t size) {
    const size_t had = memory ? malloc_usable_size(memory) : 0;
    unsigned char *grown = real_realloc(memory, size);
    if (grown && poison && size > had) {
        memset(grown + had, poison, size - had);
        ++poisoned;
    }
    return grown;
}

/* Leaves the fill in the stack below the caller, where the next calls put their locals. */
[[gnu::noinline]] static void poison_stack(void) {
    volatile unsigned char fill[64 * 1024];
    for (size_t i = 0; i < sizeof fill; ++i)
        fill[i] = poison;
}

static uint64_t run(const FrameInput *in, int fog_level, unsigned char fill) {
    poison = fill;
    poisoned = 0;
    const Scene scene = scene_open(fog_level);
    R_FramePacket packet = {0};
    poison_stack();
    scene_record(&scene, in);
    poison_stack();
    scene_end(&packet);
    const uint64_t digest = digest_list(&packet.list);
    R_FramePacketFree(&packet);
    scene_shutdown();
    Test_Check(poisoned > 0, "the renderer allocated through the filling allocator");
    poison = 0;
    return digest;
}

int main(int argc, char **argv) {
    Test_Check(argc == 3, "usage: test_determinism <width> <height>");
    const uint32_t width = (uint32_t)strtoul(argv[1], nullptr, 10);
    const uint32_t height = (uint32_t)strtoul(argv[2], nullptr, 10);
    static const uint32_t rates[] = {37, 60, 144, 984};
    enum { RATES = sizeof rates / sizeof *rates, RUNS = RATES * SCENE_PLAYERS };
    uint64_t seen[RUNS + 3];
    size_t count = 0;
    for (size_t r = 0; r < RATES; ++r) {
        for (uint32_t players = 1; players <= SCENE_PLAYERS; ++players) {
            const FrameInput in = {width, height, rates[r], players, true};
            const uint64_t first = run(&in, R_FOG_LEVEL_LINEAR, 0xA5);
            Test_Check(first == run(&in, R_FOG_LEVEL_LINEAR, 0x5A),
                       "0xA5 and 0x5A memory give bit identical lists");
            seen[count++] = first;
        }
    }
    /* Fog level, lights and the target size are inputs too. */
    FrameInput in = {width, height, 60, 1, true};
    seen[count++] = run(&in, R_FOG_LEVEL_VOLUMETRIC, 0xA5);
    in.lights = false;
    seen[count++] = run(&in, R_FOG_LEVEL_LINEAR, 0xA5);
    in.lights = true;
    ++in.width;
    seen[count++] = run(&in, R_FOG_LEVEL_LINEAR, 0xA5);
    for (size_t i = 0; i < count; ++i)
        for (size_t j = i + 1; j < count; ++j)
            Test_Check(seen[i] != seen[j], "distinct inputs give distinct lists");
    return 0;
}
