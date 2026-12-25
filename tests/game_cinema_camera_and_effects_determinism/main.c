/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Each scene gives one digest for two poison bytes at every frame rate, and another digest for
 * another rate or input. */
#include "determinism.h"

#include "motech/engine.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"

#include <stdio.h>
#include <string.h>

enum { RATES = 4, VARIANTS = 2, STACK_BYTES = 64 * 1024 };

static const int k_rates[RATES] = {37, 60, 144, 984};

MoTechEngine *g_testEngine;

void digest_bytes(uint64_t *hash, const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++)
        *hash = (*hash ^ at[i]) * UINT64_C(0x100000001B3);
}

/* Leaves the poison byte where the frames of the scene will stand, so an unset local shows as a
 * digest difference. */
[[gnu::noinline]] static void poison_stack(uint8_t poison) {
    volatile uint8_t scratch[STACK_BYTES];
    for (size_t i = 0; i < sizeof scratch; i++)
        scratch[i] = poison;
}

static uint64_t fresh(uint64_t (*scene)(Run), uint8_t poison, int hz, int variant) {
    stubs_reset(poison);
    poison_stack(poison);
    return scene((Run){.poison = poison, .hz = hz, .variant = variant});
}

int main(int argc, char **argv) {
    static const struct {
        const char *name;
        uint64_t (*scene)(Run);
    } scenes[] = {{"camera", scene_camera},
                  {"cinema", scene_cinema},
                  {"messages", scene_messages},
                  {"effects", scene_effects},
                  {"particles", scene_particles}};
    Test_Check(argc == 2, "name one scene");
    g_testEngine = motech_engine_create(nullptr);
    Test_Check(g_testEngine != nullptr &&
                   Sys_CvarsRegister(motech_engine_cvars(g_testEngine)) == MOTECH_OK,
               "the engine and its cvars start");
    Sys_EngineBind(g_testEngine);
    int ran = 0;
    for (size_t s = 0; s < sizeof scenes / sizeof scenes[0]; s++) {
        if (strcmp(argv[1], scenes[s].name) != 0)
            continue;
        uint64_t seen[RATES * VARIANTS];
        int count = 0;
        for (int r = 0; r < RATES; r++) {
            for (int v = 0; v < VARIANTS; v++) {
                const uint64_t first = fresh(scenes[s].scene, 0xA5, k_rates[r], v);
                const uint64_t second = fresh(scenes[s].scene, 0x5A, k_rates[r], v);
                if (first != second) {
                    (void)fprintf(
                        stderr,
                        "FAIL: %s at %d Hz input %d: %016llx after 0xA5, %016llx after 0x5A\n",
                        scenes[s].name, k_rates[r], v, (unsigned long long)first,
                        (unsigned long long)second);
                    return EXIT_FAILURE;
                }
                for (int i = 0; i < count; i++)
                    Test_Check(seen[i] != first, "distinct inputs give distinct digests");
                seen[count++] = first;
            }
        }
        ran = 1;
    }
    Test_Check(ran, "the scene exists");
    Sys_EngineBind(nullptr);
    motech_engine_destroy(g_testEngine);
    return 0;
}
