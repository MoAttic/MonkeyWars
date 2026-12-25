/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Truncated text, hostile cvars and rapid lifecycles of the perf log, the frame helpers, the job
 * pool and live apply. */
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_frame_ring.h"
#include "sys/sys_jobs.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_noise_seed.h"
#include "sys/sys_perf.h"
#include "sys/sys_prewarm_budget.h"
#include "sys/sys_prewarm_pace.h"
#include "sys/sys_progress_bar.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* Every prefix of a status text, each in a block of its exact size so a read past its end is
 * caught. */
static void truncated_status(void) {
    static const char status[] = "Name:\tx\nVmHWM:\t  151552 kB\nVmRSS:\t  130048 kB\n";
    const size_t need = (size_t)(strstr(status, "130048") - status) + 1;
    for (size_t length = 0; length < sizeof status; ++length) {
        char *cut = malloc(length + 1);
        Test_Check(cut != nullptr, "memory");
        memcpy(cut, status, length);
        cut[length] = '\0';
        unsigned long long rss = 0, peak = 0;
        Test_Check(Sys_PerfParseStatus(cut, &rss, &peak) == (length >= need),
                   "both numbers must be there");
        free(cut);
    }
}

static void perf_churn(void) {
    for (int i = 0; i < 1000; ++i) {
        Sys_PerfSet(i % 2 == 0);
        Sys_PerfNotePicture(&(SysPerfPicture){SIZE_MAX, SIZE_MAX, SIZE_MAX, SIZE_MAX});
        Sys_PerfFrame(0);
        Sys_PerfFrame(UINT64_MAX);
        Sys_PerfFrame(UINT64_MAX);
        Sys_PerfFrame(0);
        Test_Check(Sys_PerfEnabled() == (i % 2 == 0), "the switch holds");
    }
    /* More pictures in one second than the sample buffer holds. */
    Sys_PerfSet(true);
    for (uint64_t i = 0; i < 20000; ++i)
        Sys_PerfFrame(i);
    Sys_PerfFrame(UINT64_C(1000000000));
    Sys_PerfSet(false);
}

typedef struct {
    int waited, released;
} Fences;

static bool wait_fence(void *context, void *fence) {
    (void)fence;
    ++((Fences *)context)->waited;
    return false;
}
static void release_fence(void *context, void *fence) {
    (void)fence;
    ++((Fences *)context)->released;
}

static void frame_helpers(void) {
    Fences counts = {0};
    const SysFrameRingOps ops = {wait_fence, release_fence, &counts, nullptr};
    SysFrameRing ring = {0};
    int fence = 0;
    for (int i = 0; i < 1000; ++i) {
        Test_Check(sys_frame_ring_ready(&ring, &ops), "a ring that cannot ask is ready");
        const bool held = ring.slot[ring.next] != nullptr;
        Test_Check(sys_frame_ring_begin(&ring, &ops) == !held, "a failed wait is reported");
        sys_frame_ring_end(&ring, i % 3 ? &fence : nullptr);
        if (i % 7 == 0) {
            sys_frame_ring_clear(&ring, &ops);
            sys_frame_ring_clear(&ring, &ops);
            Test_Check(!ring.slot[0] && !ring.slot[1] && ring.next == 0, "cleared");
        }
    }
    sys_frame_ring_clear(&ring, &ops);
    Test_Check(counts.released == 666, "every kept fence is released once");

    Test_Check(sys_prewarm_batch(SYS_PREWARM_STEP_NS, 0, 0, 0) == 0 &&
                   sys_prewarm_batch(SYS_PREWARM_STEP_NS, UINT64_MAX, UINT32_MAX, 84) == 1 &&
                   sys_prewarm_batch(SYS_PREWARM_STEP_NS, 1, UINT32_MAX, 84) == 84,
               "the batch stays between one and what is left");
    Test_Check(!sys_prewarm_out_of_time(0, UINT64_MAX, 0) &&
                   sys_prewarm_out_of_time(UINT64_MAX, 0, UINT64_MAX),
               "time ends");
    Test_Check(sys_prewarm_may_continue(0, UINT64_MAX, UINT64_MAX) &&
                   !sys_prewarm_may_continue(1, 1, 2) &&
                   !sys_prewarm_may_continue(UINT64_MAX, 0, UINT64_MAX),
               "memory ends");

    static const float fractions[] = {NAN, -INFINITY, -1, -0.0f, 1e-45f, 0.5f, 1, 2, INFINITY};
    static const uint32_t targets[][2] = {{0, 0},         {0, 777},        {1337, 0},
                                          {1, 1},         {1337, 777},     {419, 1999},
                                          {20000, 10984}, {UINT32_MAX, 1}, {1, UINT32_MAX / 2}};
    for (size_t t = 0; t < sizeof targets / sizeof targets[0]; ++t) {
        const SysBarRect track = sys_progress_boot_track(targets[t][0], targets[t][1]);
        Test_Check(track.width <= targets[t][0] && track.height <= targets[t][1] && track.x >= 0 &&
                       track.y >= 0,
                   "the track stays on its target");
        for (size_t f = 0; f < sizeof fractions / sizeof fractions[0]; ++f) {
            const SysProgressBar bar = sys_progress_bar(track, fractions[f]);
            Test_Check(bar.fill.width <= track.width && bar.fill.height <= track.height,
                       "the fill stays inside");
        }
    }

    Sys_NoiseSeedSet(UINT32_MAX);
    Test_Check(Sys_NoiseSeed() == SYS_NOISE_SEED_RANGE - 1, "the top seed");
    Sys_NoiseSeedSet(0xFFFF);
    Test_Check(Sys_NoiseSeed() == 0, "only the top bits count");
}

static void count_job(void *context) {
    atomic_fetch_add((_Atomic int *)context, 1);
}

static void job_lifecycles(void) {
    Test_Check(Sys_JobsParseWorkers("-2147483649") == SYS_JOBS_AUTO &&
                   Sys_JobsParseWorkers("-2") == SYS_JOBS_AUTO &&
                   Sys_JobsParseWorkers("2147483648") == SYS_JOBS_AUTO &&
                   Sys_JobsParseWorkers("3x") == SYS_JOBS_AUTO &&
                   Sys_JobsParseWorkers("2147483647") == INT_MAX,
               "worker text");
    Test_Check(Sys_JobsResolveWorkers(INT_MAX, 1) == SYS_JOBS_MAX_WORKERS &&
                   Sys_JobsResolveWorkers(INT_MIN, 0) == 1 &&
                   Sys_JobsResolveWorkers(SYS_JOBS_AUTO, UINT_MAX) == SYS_JOBS_MAX_WORKERS,
               "worker counts");
    Test_Check(Sys_JobsCreate(0, SIZE_MAX) == nullptr, "a queue no memory holds");
    Sys_JobsDestroy(nullptr);
    Test_Check(!Sys_JobsSubmit(nullptr, count_job, nullptr, nullptr) && !Sys_JobsRunOne(nullptr) &&
                   !Sys_JobsQueued(nullptr) && !Sys_JobsWorkers(nullptr) &&
                   !Sys_JobsCapacity(nullptr) && !Sys_JobsGetStats(nullptr).submitted,
               "no pool");

    _Atomic int ran = 0;
    Sys_JobsSubmitOrRun(nullptr, count_job, &ran, nullptr);
    Sys_JobsSubmitOrRun(nullptr, nullptr, &ran, nullptr);
    Test_Check(atomic_load(&ran) == 1, "no pool runs the job here");

    for (int i = 0; i < 100; ++i) {
        atomic_store(&ran, 0);
        Sys_Jobs *jobs = Sys_JobsCreate(i % 4 == 0 ? 0U : (unsigned)(i % 4), 1);
        Test_Check(jobs != nullptr, "create");
        Sys_JobFence fence = {0};
        Test_Check(!Sys_JobsSubmit(jobs, nullptr, nullptr, &fence) && Sys_JobFenceDone(&fence),
                   "no function");
        for (int j = 0; j < 8; ++j)
            Sys_JobsSubmitOrRun(jobs, count_job, &ran, &fence);
        Sys_JobsWait(jobs, &fence);
        Sys_JobsWait(jobs, &fence);
        Test_Check(atomic_load(&ran) == 8, "every job ran once");
        Sys_JobsDestroy(jobs);
    }
}

typedef struct {
    int calls;
    unsigned monitor, samples;
    SysDisplay display;
} Platform;

static bool threading(void *user, int workers, bool smp, char *error, size_t capacity) {
    (void)workers, (void)smp, (void)error, (void)capacity;
    ++((Platform *)user)->calls;
    return false;
}
static bool monitor(void *user, unsigned index, char *error, size_t capacity) {
    (void)error, (void)capacity;
    ((Platform *)user)->monitor = index;
    return true;
}
static bool display(void *user, const SysDisplay *want, SysDisplay *got, char *error,
                    size_t capacity) {
    (void)got, (void)error, (void)capacity;
    ((Platform *)user)->display = *want;
    return false;
}
static bool msaa(void *user, unsigned samples, char *error, size_t capacity) {
    (void)error, (void)capacity;
    ((Platform *)user)->samples = samples;
    return false;
}

static void set(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    Test_Check(motech_cvar_register(cvars, name, value, 0) != nullptr, name);
    Test_Check(motech_cvar_set(cvars, name, value) == MOTECH_OK, name);
}

static void live_apply(void) {
    Platform state = {0};
    SysLivePlatform platform = {.user = &state,
                                .threading = threading,
                                .monitor = monitor,
                                .display = display,
                                .msaa = msaa};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars != nullptr, "registry");
    char error[512] = "";

    SysDisplay shown;
    SysPresentation presentation;
    SysLiveAudio audio;
    Test_Check(!SysLive_ReadDisplay(nullptr, &shown) && !SysLive_ReadDisplay(cvars, nullptr) &&
                   !SysLive_ReadPresentation(nullptr, &presentation) &&
                   !SysLive_ReadPresentation(cvars, nullptr) &&
                   !SysLive_ReadAudio(nullptr, &audio) && !SysLive_ReadAudio(cvars, nullptr),
               "missing arguments");
    Test_Check(!SysLive_Apply(nullptr, SYS_LIVE_DISPLAY, cvars, error, sizeof error) &&
                   strstr(error, "no platform"),
               "no platform");
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DISPLAY, nullptr, nullptr, 0),
               "no registry and no room");
    for (int domain = SYS_LIVE_THREADING; domain < SYS_LIVE_DOMAIN_COUNT; ++domain)
        Test_Check(!SysLive_Apply(&platform, (SysLiveDomain)domain, cvars, error, sizeof error) &&
                       error[0],
                   "an empty registry refuses every domain");
    Test_Check(state.calls == 0, "before any platform call");
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DOMAIN_COUNT, cvars, error, sizeof error) &&
                   strstr(error, "unknown"),
               "no such domain");

    char small[4];
    memset(small, 'x', sizeof small);
    Test_Check(!SysLive_Apply(&platform, (SysLiveDomain)INT_MAX, cvars, small, sizeof small) &&
                   !strcmp(small, "liv"),
               "the reason is cut to its buffer");

    set(cvars, SYS_CVAR_WORKER_THREADS, "-1");
    set(cvars, SYS_CVAR_SMP, "1");
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_THREADING, cvars, error, sizeof error) &&
                   state.calls == 1 && strstr(error, "without a reason"),
               "a silent refusal still has a reason");

    set(cvars, SYS_CVAR_WINDOW_WIDTH, "20000");
    set(cvars, SYS_CVAR_WINDOW_HEIGHT, "10984");
    set(cvars, SYS_CVAR_FULLSCREEN, "0");
    set(cvars, SYS_CVAR_RENDER_SCALE, "100");
    set(cvars, SYS_CVAR_ASPECT_RATIO, "0");
    set(cvars, SYS_CVAR_DISPLAY, "0");
    set(cvars, "r_renderScaleSmooth", "0");
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DISPLAY, cvars, error, sizeof error) &&
                   state.display.width == 20000 && state.display.height == 10984 &&
                   strstr(error, "windowed 20000x10984"),
               "a huge window reaches the platform as asked");
    static const char *const no_size[] = {"0", "-1", "-2147483648"};
    for (size_t i = 0; i < sizeof no_size / sizeof no_size[0]; ++i) {
        set(cvars, SYS_CVAR_WINDOW_WIDTH, no_size[i]);
        Test_Check(!SysLive_ReadDisplay(cvars, &shown), no_size[i]);
    }

    static const char *const graphics[] = {
        "r_brightness",   "r_textureFilter", "r_msaa", "r_dynamicLighting",
        "r_lightingMode", "r_shadowQuality", "r_fov",  "r_fog",
        "r_fov1",         "r_fov2",          "r_fov3", "r_fov4",
        "r_fov5",         "r_fov6",          "r_fov7", "r_fov8"};
    for (size_t i = 0; i < sizeof graphics / sizeof graphics[0]; ++i)
        set(cvars, graphics[i], "0");
    set(cvars, "r_msaa", "-2147483648");
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_GRAPHICS, cvars, error, sizeof error) &&
                   state.samples == 1,
               "a negative sample count is off");

    set(cvars, SYS_CVAR_AUDIO_DEVICE, "auto");
    set(cvars, SYS_CVAR_AUDIO_CHANNELS, "5.1 ");
    set(cvars, SYS_CVAR_AUDIO_SPATIAL, "off");
    Test_Check(!SysLive_ReadAudio(cvars, &audio), "a layout with a blank");
    set(cvars, SYS_CVAR_AUDIO_CHANNELS, "7.1");
    Test_Check(SysLive_ReadAudio(cvars, &audio) && audio.channels == SYS_LIVE_CHANNELS_7_1,
               "seven one");
    set(cvars, SYS_CVAR_AUDIO_SPATIAL, "");
    Test_Check(!SysLive_ReadAudio(cvars, &audio), "an empty mode");

    set(cvars, SYS_CVAR_FPS_UNLOCK, "1");
    set(cvars, SYS_CVAR_VSYNC, "1");
    set(cvars, SYS_CVAR_VRR, "0");
    static const char *const caps[] = {"37", "984"};
    for (size_t i = 0; i < sizeof caps / sizeof caps[0]; ++i) {
        set(cvars, SYS_CVAR_FPS_CAP, caps[i]);
        Test_Check(SysLive_ReadPresentation(cvars, &presentation) &&
                       presentation.cap_policy == SYS_CAP_FIXED &&
                       presentation.cap_hz == (unsigned)strtoul(caps[i], nullptr, 10),
                   "an odd rate");
    }
    set(cvars, SYS_CVAR_FPS_CAP, "4294967333");
    Test_Check(!SysLive_ReadPresentation(cvars, &presentation), "a rate that would wrap");
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    truncated_status();
    perf_churn();
    frame_helpers();
    job_lifecycles();
    live_apply();
    return 0;
}
