/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The live apply seam (sys/sys_live.c, sys_live_apply.c) over a recording platform, and the windows
 * and percentiles of the performance log (sys/sys_perf.c) at several frame rates. */
#include "digest.h"
#include "sys/sys_cvars.h"
#include "sys/sys_live.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_perf.h"

#include "motech/status.h"
#include "../test_text.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

enum Call {
    THREADING,
    BACKEND,
    MONITOR,
    DISPLAY,
    PRESENTATION,
    BRIGHTNESS,
    FILTER,
    OLED_CARE,
    CRT,
    MSAA,
    LIGHTING,
    FOG,
    FOV,
    MODS,
    DIRTY,
    CALLS
};

typedef struct Fake {
    Digest digest;
    unsigned calls[CALLS];
    int refuse; /* the call that refuses, or -1 */
    unsigned refusals_left;
    SysDisplay display;
    SysPresentation presentation;
    unsigned samples;
} Fake;

static bool record(Fake *fake, enum Call call, uint64_t a, uint64_t b, char *error,
                   size_t capacity) {
    ++fake->calls[call];
    digest_number(&fake->digest, (uint64_t)call);
    digest_number(&fake->digest, a);
    digest_number(&fake->digest, b);
    if ((int)call == fake->refuse && fake->refusals_left) {
        --fake->refusals_left;
        Test_Text(error, capacity, "refused by the fake");
        return false;
    }
    return true;
}

static bool threading(void *user, int workers, bool smp, char *error, size_t capacity) {
    return record(user, THREADING, (uint64_t)(int64_t)workers, smp, error, capacity);
}
static bool backend(void *user, const char *renderer, const char *adapter, char *error,
                    size_t capacity) {
    Fake *fake = user;
    digest_text(&fake->digest, renderer);
    digest_text(&fake->digest, adapter);
    return record(fake, BACKEND, 0, 0, error, capacity);
}
static bool monitor(void *user, unsigned index, char *error, size_t capacity) {
    return record(user, MONITOR, index, 0, error, capacity);
}
static bool display(void *user, const SysDisplay *want, SysDisplay *got, char *error,
                    size_t capacity) {
    Fake *fake = user;
    fake->display = *want;
    *got = *want;
    digest_number(&fake->digest, (uint64_t)(int64_t)want->mode);
    digest_number(&fake->digest, (uint64_t)(int64_t)want->aspect_ratio);
    return record(fake, DISPLAY, want->width, want->height, error, capacity);
}
static bool presentation(void *user, const SysPresentation *want, SysPresentation *got, char *error,
                         size_t capacity) {
    Fake *fake = user;
    fake->presentation = *want;
    *got = *want;
    digest_number(&fake->digest, want->unlock);
    digest_number(&fake->digest, want->vsync);
    digest_number(&fake->digest, want->vrr);
    return record(fake, PRESENTATION, (uint64_t)want->cap_policy, want->cap_hz, error, capacity);
}
static bool brightness(void *user, int percent, char *error, size_t capacity) {
    return record(user, BRIGHTNESS, (uint64_t)(int64_t)percent, 0, error, capacity);
}
static bool texture_filter(void *user, int mode, char *error, size_t capacity) {
    return record(user, FILTER, (uint64_t)(int64_t)mode, 0, error, capacity);
}
static bool oled_care(void *user, int mode, char *error, size_t capacity) {
    return record(user, OLED_CARE, (uint64_t)(int64_t)mode, 0, error, capacity);
}
static bool crt(void *user, bool on, char *error, size_t capacity) {
    return record(user, CRT, on, 0, error, capacity);
}
static bool msaa(void *user, unsigned samples, char *error, size_t capacity) {
    Fake *fake = user;
    fake->samples = samples;
    return record(fake, MSAA, samples, 0, error, capacity);
}
static bool lighting(void *user, int mode, bool weapon, bool prop, int shadow, bool bump,
                     char *error, size_t capacity) {
    Fake *fake = user;
    digest_number(&fake->digest, weapon);
    digest_number(&fake->digest, prop);
    digest_number(&fake->digest, bump);
    return record(fake, LIGHTING, (uint64_t)(int64_t)mode, (uint64_t)(int64_t)shadow, error, capacity);
}
static void fog(void *user, int level) {
    (void)record(user, FOG, (uint64_t)(int64_t)level, 0, NULL, 0);
}
static void particles(void *user, int level) {
    digest_number(&((Fake *)user)->digest, (uint64_t)(int64_t)level);
}
static void texture_interp(void *user, bool on) {
    digest_number(&((Fake *)user)->digest, on);
}
static void fov(void *user, int player, int degrees) {
    (void)record(user, FOV, (uint64_t)(int64_t)player, (uint64_t)(int64_t)degrees, NULL, 0);
}
static bool mods(void *user, const char *fs_game, char *error, size_t capacity) {
    Fake *fake = user;
    digest_text(&fake->digest, fs_game);
    return record(fake, MODS, 0, 0, error, capacity);
}
static void textures_dirty(void *user) {
    (void)record(user, DIRTY, 0, 0, NULL, 0);
}

static void set(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    Test_Check(motech_cvar_set(cvars, name, value) == MOTECH_OK, value);
}

static void forget(Fake *fake) {
    memset(fake->calls, 0, sizeof fake->calls);
}

static unsigned total_calls(const Fake *fake) {
    unsigned total = 0;
    for (size_t i = 0; i < CALLS; ++i)
        total += fake->calls[i];
    return total;
}

static uint64_t live_sequence(unsigned char poison) {
    Fake fake;
    memset(&fake, poison, sizeof fake);
    fake.digest = digest_start();
    fake.refuse = -1;
    fake.refusals_left = 0;
    forget(&fake);
    SysLivePlatform platform = {&fake,        threading,  backend,        monitor, display,
                                presentation, brightness, texture_filter, oled_care, crt,
                                msaa,         lighting,   fog,            particles, texture_interp,
                                fov,          mods,       textures_dirty};
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "cvars");
    SysLive live;
    memset(&live, poison, sizeof live);
    Test_Check(SysLive_Init(&live, cvars, SysLive_Apply, &platform), "the seam starts");
    Test_Check(SysLive_Reconcile(&live) == 0 && !total_calls(&fake), "nothing is dirty at start");

    static const struct {
        const char *width, *height, *cap;
        unsigned w, h, hz;
    } steps[] = {{"1", "1", "37", 1, 1, 37},
                 {"1337", "777", "60", 1337, 777, 60},
                 {"419", "1999", "984", 419, 1999, 984},
                 {"16384", "10984", "2", 16384, 10984, 2}};
    for (size_t i = 0; i < sizeof steps / sizeof *steps; ++i) {
        set(cvars, SYS_CVAR_WINDOW_WIDTH, steps[i].width);
        set(cvars, SYS_CVAR_WINDOW_HEIGHT, steps[i].height);
        set(cvars, SYS_CVAR_FPS_CAP, steps[i].cap);
        forget(&fake);
        Test_Check(SysLive_Reconcile(&live) == 0, "applies");
        Test_Check(fake.display.width == steps[i].w && fake.display.height == steps[i].h &&
                       fake.presentation.cap_policy == SYS_CAP_FIXED &&
                       fake.presentation.cap_hz == steps[i].hz,
                   "size and cap reach the platform");
        Test_Check(total_calls(&fake) == 3, "monitor, display and presentation alone");
    }

    forget(&fake);
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_WINDOW_WIDTH, "100001") == MOTECH_ERR_INVALID &&
                   motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "1") == MOTECH_ERR_INVALID &&
                   SysLive_Reconcile(&live) == 0 && !total_calls(&fake),
               "a refused write dirties nothing");

    /* Every domain at once. */
    set(cvars, SYS_CVAR_WORKER_THREADS, "3");
    set(cvars, SYS_CVAR_RENDERER, "software");
    set(cvars, SYS_CVAR_FS_GAME, "mod_1");
    set(cvars, "r_fov3", "90");
    Test_Check(SysLive_Collect(&live) == 4, "four domains are dirty");
    Test_Check(SysLive_Reconcile(&live) == 0, "all apply");
    Test_Check(fake.calls[THREADING] == 1 && fake.calls[BACKEND] == 1 && fake.calls[DISPLAY] == 1 &&
                   fake.calls[PRESENTATION] == 1 && fake.calls[MSAA] == 1 && fake.samples == 1 &&
                   fake.calls[FOV] == 2 && fake.calls[MODS] == 1 && fake.calls[DIRTY] == 2,
               "each domain applies once");

    /* A write and its undo before the reconcile still applies the domain. */
    set(cvars, "r_msaa", "4");
    set(cvars, "r_msaa", "0");
    forget(&fake);
    Test_Check(SysLive_Reconcile(&live) == 0 && fake.calls[MSAA] == 1, "a mark survives the undo");

    set(cvars, SYS_CVAR_WINDOW_WIDTH, "640");
    fake.refuse = DISPLAY;
    fake.refusals_left = 1;
    forget(&fake);
    Test_Check(SysLive_Reconcile(&live) == 1 && fake.calls[DISPLAY] == 2 && !live.failed,
               "a refused display rolls back");
    Test_Check(!strcmp(Sys_CvarText(cvars, SYS_CVAR_WINDOW_WIDTH), "16384") &&
                   fake.display.width == 16384 && live.refusal_count == 1 &&
                   live.refusals[0].domain == SYS_LIVE_DISPLAY,
               "the last working width is back");
    digest_text(&fake.digest, live.refusals[0].error);

    set(cvars, SYS_CVAR_RENDERER, "vulkan");
    fake.refuse = BACKEND;
    fake.refusals_left = 1;
    forget(&fake);
    Test_Check(SysLive_Reconcile(&live) == 1 && fake.calls[BACKEND] == 2 &&
                   fake.calls[DISPLAY] == 1 && fake.calls[PRESENTATION] == 1 &&
                   fake.calls[MSAA] == 1,
               "a refused backend applies its dependents again");
    Test_Check(!strcmp(Sys_CvarText(cvars, SYS_CVAR_RENDERER), "software"), "the backend is back");
    digest_text(&fake.digest, live.refusals[0].error);

    /* The last field of view cvar has a rollback value like the first. */
    set(cvars, "r_fov8", "110");
    fake.refuse = MSAA;
    fake.refusals_left = 1;
    Test_Check(SysLive_Reconcile(&live) == 1 && !strcmp(Sys_CvarText(cvars, "r_fov8"), "0"),
               "a refused graphics change puts every field of view back");

    set(cvars, SYS_CVAR_FS_GAME, "mod_2");
    fake.refuse = MODS;
    fake.refusals_left = 2;
    forget(&fake);
    Test_Check(SysLive_Reconcile(&live) == -1 && live.failed && fake.calls[MODS] == 2,
               "a refused rollback is an unknown state");

    set(cvars, "r_brightness", "0");
    Test_Check(SysLive_SetGood(&live, "r_brightness", "not a number"), "a hostile rollback value");
    Test_Check(!SysLive_SetGood(&live, SYS_CVAR_NET_NAME, "x") &&
                   !SysLive_SetGood(&live, "r_brightness", NULL),
               "no rollback value without a domain or text");
    fake.refuse = BRIGHTNESS;
    fake.refusals_left = 1;
    Test_Check(SysLive_Reconcile(&live) == -1, "a cvar that refuses its rollback value fails");

    char error[SYS_LIVE_ERROR];
    memset(error, poison, sizeof error);
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DOMAIN_COUNT, cvars, error, sizeof error) &&
                   strstr(error, "unknown") != NULL,
               "a domain past the end");
    Test_Check(!strcmp(SysLive_DomainName((SysLiveDomain)99), "Unknown") &&
                   !SysLive_IsDirty(&live, (SysLiveDomain)99),
               "a hostile domain number");
    SysLive_MarkDirty(&live, (SysLiveDomain)-1);
    motech_cvar_registry_destroy(cvars);
    return fake.digest.value;
}

/* Runs Sys_PerfFrame with stderr in a temporary file, so the lines can be read back. */
typedef struct Capture {
    FILE *file;
    int saved;
} Capture;

static Capture capture_start(void) {
    Capture capture = {tmpfile(), -1};
    Test_Check(capture.file != NULL, "a temporary file");
    Test_Flush(stderr);
    capture.saved = dup(STDERR_FILENO);
    Test_Check(capture.saved >= 0 && dup2(fileno(capture.file), STDERR_FILENO) >= 0, "redirect");
    return capture;
}

static void capture_end(Capture *capture) {
    Test_Flush(stderr);
    Test_Check(dup2(capture->saved, STDERR_FILENO) >= 0, "restore");
    (void)close(capture->saved);
    Test_Check(fseek(capture->file, 0L, SEEK_SET) == 0, "back to the first line");
}

static int compare_us(const void *a, const void *b) {
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

enum { SECONDS = 3, FRAMES_MAX = 4096 };

/* Compares the next captured line with the expected text up to the memory numbers, which differ
 * from run to run. */
static void expect_line(Capture *capture, const char *expected, Digest *digest) {
    char line[512];
    Test_Check(fgets(line, sizeof line, capture->file) != NULL, "a line a second");
    char *memory = strstr(line, " rss_mib=");
    Test_Check(memory != NULL, "the memory numbers");
    *memory = '\0';
    if (strcmp(line, expected) != 0) {
        (void)fprintf(stderr, "got      %s\nexpected %s\n", line, expected);
        Test_Check(false, "the line of the second");
    }
    digest_text(digest, line);
}

static void perf_rate(unsigned hz, unsigned char poison, Digest *digest) {
    static uint64_t times[SECONDS * FRAMES_MAX];
    static uint32_t samples[FRAMES_MAX];
    static char expected[SECONDS][256];
    memset(times, poison, sizeof times);
    memset(samples, poison, sizeof samples);

    const uint64_t period = UINT64_C(1000000000) / hz;
    uint64_t now = UINT64_C(5000000000), second = now, last = now;
    size_t frames = 0, count = 0, reports = 0;
    while (reports < SECONDS) {
        now += period + (uint64_t)((frames * 7919u) % 101u) * 1000u;
        times[frames++] = now;
        samples[count++] = (uint32_t)((now - last) / 1000u);
        last = now;
        if (now - second < 1000000000u)
            continue;
        qsort(samples, count, sizeof *samples, compare_us);
        uint64_t sum = 0;
        for (size_t i = 0; i < count; ++i)
            sum += samples[i];
        /* The nearest rank below, in whole samples. */
        const size_t p99 = (count - 1) * 99 / 100;
        Test_Text(expected[reports], sizeof expected[reports],
                       "perf: t=%zu pictures=%zu fps=%.1f ms_avg=%.2f ms_p99=%.2f ms_max=%.2f "
                       "passes=%.1f batches=%.1f vertices=%.0f indices=%.0f",
                       reports + 1, count, (double)count * 1e9 / (double)(now - second),
                       (double)sum / (double)count / 1000.0, (double)samples[p99] / 1000.0,
                       (double)samples[count - 1] / 1000.0, 3.0, 37.0, 984.0, 1337.0);
        ++reports;
        second = now;
        count = 0;
    }

    const SysPerfPicture picture = {3, 37, 984, 1337};
    Capture capture = capture_start();
    Sys_PerfSet(true);
    Sys_PerfFrame(UINT64_C(5000000000));
    for (size_t i = 0; i < frames; ++i) {
        Sys_PerfNotePicture(&picture);
        Sys_PerfFrame(times[i]);
    }
    Sys_PerfSet(false);
    capture_end(&capture);
    for (size_t i = 0; i < SECONDS; ++i)
        expect_line(&capture, expected[i], digest);
    Test_Check(fgetc(capture.file) == EOF, "no other line");
    Test_Close(capture.file);
}

static void perf_hostile(Digest *digest) {
    const SysPerfPicture picture = {100, 100, 100, 100};
    Capture capture = capture_start();
    Sys_PerfSet(false);
    Sys_PerfNotePicture(&picture);
    Sys_PerfFrame(0);
    Sys_PerfFrame(UINT64_C(9000000000));

    /* A clock that steps back starts a fresh second, and a stall past 32 bits of microseconds is
     * held. */
    Sys_PerfSet(true);
    Sys_PerfNotePicture(NULL);
    Sys_PerfFrame(UINT64_C(7000000000));
    Sys_PerfFrame(UINT64_C(7500000000));
    Sys_PerfFrame(1000);
    Sys_PerfFrame(UINT64_C(1000) + UINT64_C(5000000000000));
    /* More frames than the window keeps: the count goes on, the average and the rank are of the first 16384 and the
     * worst frame is of all of them. */
    const uint64_t base = UINT64_C(6000000000000);
    Sys_PerfSet(true);
    Sys_PerfFrame(base);
    for (uint64_t i = 1; i <= 20000; ++i)
        Sys_PerfFrame(base + i * 1000u);
    Sys_PerfFrame(base + UINT64_C(1000000000));
    Sys_PerfSet(false);
    capture_end(&capture);
    const double held = (double)UINT32_MAX / 1000.0;
    char stall[256];
    Test_Text(stall, sizeof stall,
                   "perf: t=1 pictures=1 fps=0.0 ms_avg=%.2f ms_p99=%.2f ms_max=%.2f "
                   "passes=0.0 batches=0.0 vertices=0 indices=0",
                   held, held, held);
    expect_line(&capture, stall, digest);
    expect_line(&capture,
                "perf: t=1 pictures=20001 fps=20001.0 ms_avg=0.00 ms_p99=0.00 ms_max=980.00 "
                "passes=0.0 batches=0.0 vertices=0 indices=0",
                digest);
    Test_Close(capture.file);
}

static uint64_t perf_sequence(unsigned char poison) {
    Digest digest = digest_start();
    static const unsigned rates[] = {1, 37, 60, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i)
        perf_rate(rates[i], poison, &digest);
    perf_hostile(&digest);
    return digest.value;
}

static void status_text(void) {
    unsigned long long rss = 37, peak = 60;
    Test_Check(Sys_PerfParseStatus("VmHWM:\t984 kB\nVmRSS:\t419 kB\n", &rss, &peak) && rss == 419 &&
                   peak == 984,
               "the memory lines");
    static const char *const hostile[] = {"",
                                          "VmRSS: 1",
                                          "VmRSS: -1\nVmHWM: 2",
                                          "VmRSS:\n1\nVmHWM: 2",
                                          "VmRSS: 1\nVmHWM: x",
                                          "VmRSS: 99999999999999999999999\nVmHWM: 2"};
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i)
        Test_Check(!Sys_PerfParseStatus(hostile[i], &rss, &peak), "a damaged status text");
    Test_Check(!Sys_PerfParseStatus(NULL, &rss, &peak) && !Sys_PerfEnabled(), "no text");
}

int main(void) {
    digest_repeats(live_sequence, "the live apply sequence repeats bit for bit");
    digest_repeats(perf_sequence, "the performance lines repeat bit for bit");
    status_text();
    return 0;
}
