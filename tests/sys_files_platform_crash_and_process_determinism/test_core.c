/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_core.c, sys_noise_seed.c, the fence of sys_thread.c and the prewarm pace: seeds, video
 * settings, the allocator, the headless lifecycle, and in a scenario of their own the ticks at odd
 * rates. Wall clock values are checked and never digested. */
#include "sys/sys_local.h"
#include "sys/sys_noise_seed.h"
#include "motech/gpu_prewarm.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include "test_harness.h"

#include <math.h>
#include <string.h>
#include <unistd.h>

static void log_to_digest(void *user, int category, SDL_LogPriority priority, const char *message) {
    (void)priority;
    if (category == SDL_LOG_CATEGORY_APPLICATION)
        Digest_Text(user, message);
}

static int seed_from_thread(void *context) {
    Sys_NoiseSeedSet(*(const uint32_t *)context);
    return (int)Sys_NoiseSeed();
}

static void noise_seeds(Run *run) {
    if (run->first)
        Test_Check(Sys_NoiseSeed() == 0, "the seed is zero before the first draw");
    static const uint32_t draws[] = {0, 1, 0xFFFFu, 0x10000u, 0x5A5AA5A5u, 0xA5A55A5Au, UINT32_MAX};
    for (size_t i = 0; i < sizeof draws / sizeof *draws; ++i) {
        Sys_NoiseSeedSet(draws[i]);
        Test_Check(Sys_NoiseSeed() == draws[i] >> 16u && Sys_NoiseSeed() < SYS_NOISE_SEED_RANGE,
                   "the top half");
        Digest_Number(run, Sys_NoiseSeed());
    }
    uint32_t draw = 0x1337ABCDu;
    Sys_Thread *thread = Sys_ThreadStart("seed", seed_from_thread, &draw);
    Test_Check(thread != NULL && Sys_ThreadJoin(thread) == 0x1337, "a thread draws");
    Test_Check(Sys_NoiseSeed() == 0x1337u, "another thread reads the draw");
    Digest_Number(run, Sys_NoiseSeed());
}

static void video_settings(Run *run) {
    static const float levels[] = {0.0f, 0.37f, 1.0f, 4.0f, -0.1f, 4.1f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof levels / sizeof *levels; ++i) {
        const bool taken = Sys_SetBrightness(levels[i]);
        const float kept = Sys_GetBrightness();
        Digest_Number(run, taken);
        Digest_Bytes(run, &kept, sizeof kept);
    }
    for (int filter = -1; filter <= 3; ++filter) {
        Digest_Number(run, Sys_SetTextureFilter((Sys_TextureFilter)filter));
        Digest_Number(run, (uint64_t)Sys_GetTextureFilter());
    }
    Sys_SetWorldSmooth(false);
    Digest_Number(run, Sys_GetWorldSmooth());
    Sys_SetWorldSmooth(true);
    Digest_Number(run, Sys_GetWorldSmooth());
    Test_Check(Sys_SetBrightness(1.0f) && Sys_SetTextureFilter(SYS_TEXTURE_FILTER_HARDWARE),
               "defaults are back");
}

static void memory(Run *run) {
    static const size_t sizes[] = {0, 1, 1337, 65537};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        unsigned char *bytes = Sys_Alloc(sizes[i]);
        Test_Check(bytes != NULL, "allocated");
        for (size_t at = 0; at < sizes[i]; ++at)
            Test_Check(bytes[at] == 0, "the allocation is zeroed");
        Digest_Bytes(run, bytes, sizes[i]);
        memset(bytes, run->poison, sizes[i]);
        Sys_Free(bytes);
    }
    Test_Check(Sys_Alloc(SIZE_MAX) == NULL, "an impossible allocation is refused");
    Sys_Free(NULL);
    Sys_Assert(true, "true", "test_core.c", 1);
}

static void pace_and_fence(Run *run) {
    Sys_Fence fence;
    Test_Check(Sys_FenceInit(&fence, 0), "a fence");
    for (size_t i = 0; i < RATE_COUNT; ++i) {
        const uint64_t step = UINT64_C(1000000000) / test_rates[i];
        const uint32_t counts[] = {0, 1, 7, 419};
        for (size_t c = 0; c < sizeof counts / sizeof *counts; ++c) {
            Digest_Number(run, motech_gpu_prewarm_batch(step, 0, counts[c], 1337));
            Digest_Number(run, motech_gpu_prewarm_batch(step, 3000000, counts[c], 1337));
            Digest_Number(run, motech_gpu_prewarm_batch(step, UINT64_MAX, counts[c], 1337));
            Digest_Number(run, motech_gpu_prewarm_batch(step, 3000000, counts[c], 0));
        }
        Digest_Number(run, motech_gpu_prewarm_spent(step, 0, step));
        Digest_Number(run, motech_gpu_prewarm_spent(step - 1, 0, step));
        Digest_Number(run, motech_gpu_prewarm_spent(0, step, step));
        /* The rates rise, so the fence does. A lower value changes nothing. */
        Sys_FenceSignal(&fence, test_rates[i]);
        Sys_FenceSignal(&fence, 1);
        Test_Check(Sys_FenceReached(&fence, test_rates[i]) &&
                       !Sys_FenceReached(&fence, test_rates[i] + 1u),
                   "the fence only rises");
        Test_Check(Sys_FenceWaitFor(&fence, test_rates[i], 0), "a reached value waits for nothing");
        Digest_Number(run, Sys_FenceValue(&fence));
    }
    Sys_FenceClose(&fence);

    const uint64_t before = Sys_Nanoseconds();
    Sys_Sleep(1);
    Test_Check(Sys_Nanoseconds() - before >= UINT64_C(1000000),
               "the clock moves forward by the sleep");
}

static Sys_Config config_of(void) {
    const Sys_Config config = {.application_id = "sys-determinism",
                               .window_title = "Determinism",
                               .width = 1337,
                               .height = 419,
                               .headless = true};
    return config;
}

static void ticks_at(Run *run, uint32_t rate) {
    const Sys_Config config = config_of();
    Test_Check(Sys_Init(&config), "the platform starts");
    const uint64_t start = Sys_Nanoseconds();
    Test_Check(Sys_StartTicks(rate) && !Sys_StartTicks(rate), "one tick source a lifetime");
    Sys_Input input;
    memset(&input, run->poison, sizeof input);
    Test_Check(Sys_WaitTick(&input), "a tick wakes the waiter");
    Test_Check(Sys_Nanoseconds() - start >= UINT64_C(1000000000) / rate, "no tick comes early");
    Digest_Number(run, input.quit);
    for (size_t i = 0; i < SYS_PLAYERS; ++i)
        Digest_Number(run, input.pads[i].connected);
    Sys_Shutdown();
}

static void lifecycle(Run *run) {
    Test_Env("RECOMPLAUNCHER_DATA", "data");
    Sys_Input input;
    const Sys_Config config = config_of();
    for (int cycle = 0; cycle < 3; ++cycle) {
        Test_Check(!Sys_StartTicks(60) && !Sys_WaitTick(&input), "ticks need a started platform");
        Test_Check(Sys_Init(&config) && !Sys_Init(&config), "one start");
        Test_Check(!Sys_StartTicks(0) && !Sys_StartTicks(1001) && !Sys_WaitTick(&input),
                   "no such rate");
        Digest_Text(run, Sys_UserPath(SYS_PATH_DATA));
        Digest_Text(run, Sys_UserPath(SYS_PATH_CONFIG));
        Sys_Shutdown();
        Sys_Shutdown();
        Test_Check(!Sys_UserPath(SYS_PATH_DATA), "shutdown forgets the folders");
    }
    Test_Check(rmdir("data/config") == 0 && rmdir("data") == 0, "the user folders go");
    Test_Env("RECOMPLAUNCHER_DATA", NULL);
}

void Scenario_Ticks(Run *run) {
    SDL_SetLogOutputFunction(log_to_digest, run);
    Test_Env("RECOMPLAUNCHER_DATA", "data");
    /* The second pass only looks for growth, so one short tick is enough there. */
    for (size_t i = run->first ? 0 : RATE_COUNT - 1; i < RATE_COUNT; ++i)
        ticks_at(run, test_rates[i]);
    Test_Check(rmdir("data/config") == 0 && rmdir("data") == 0, "the user folders go");
    Test_Env("RECOMPLAUNCHER_DATA", NULL);
    SDL_Quit();
}

void Scenario_Core(Run *run) {
    SDL_SetLogOutputFunction(log_to_digest, run);
    noise_seeds(run);
    video_settings(run);
    memory(run);
    pace_and_fence(run);
    lifecycle(run);
    SDL_Quit();
}
