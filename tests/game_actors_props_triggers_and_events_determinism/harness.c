/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness.h"

#include "SCENE/LEVEL_SECTIONS.H"

#include <setjmp.h>

extern void Scene_LoadSceneResources(Shared_World *world, s32 resource);

const int g_tickRates[RATE_COUNT] = {37, 60, 144, 984};

static jmp_buf s_loaded;

const CacheSectionSet *Cache_RootSections(void) {
    static const CacheSectionSet root;
    return &root;
}

/** The first call after the loader has reset the world. */
void Cache_DrainAndCompactResources(s32 unused) {
    (void)unused;
    longjmp(s_loaded, 1);
}

void Digest_Start(Digest *digest) {
    digest->value = 14695981039346656037ULL;
}

void Digest_Int(Digest *digest, int64_t value) {
    for (unsigned shift = 0; shift < 64U; shift += 8U) {
        digest->value ^= (uint8_t)((uint64_t)value >> shift);
        digest->value *= 1099511628211ULL;
    }
}

void Digest_Float(Digest *digest, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    Digest_Int(digest, bits);
}

float Harness_FrameStep(int tickRate) {
    return 30.0f / (float)tickRate;
}

void Harness_ReloadScene(void) {
    if (setjmp(s_loaded) == 0) {
        Scene_LoadSceneResources(&g_world, 0);
        Test_Check(false, "the load reaches the pack");
    }
}

void Harness_FreshWorld(unsigned char poison) {
    memset(&g_world, poison, sizeof g_world);
    Harness_ReloadScene();
}

void *Harness_Poisoned(size_t size, unsigned char poison) {
    void *block = malloc(size);
    Test_Check(block != NULL, "the fixture is allocated");
    memset(block, poison, size);
    return block;
}

uint64_t Harness_Deterministic(uint64_t (*run)(int input, unsigned char poison), int input,
                               const char *what) {
    const uint64_t first = run(input, POISON_A);
    const uint64_t second = run(input, POISON_B);
    Test_Check(first == second, what);
    return first;
}
