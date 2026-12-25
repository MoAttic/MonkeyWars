/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Cvars, console commands, the job pool, the perf log, the prepack screen, live apply,
 * threads and the quit wake. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdatomic.h>

#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_commands.h"
#include "sys/sys_cvars.h"
#include "sys/sys_jobs.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_perf.h"
#include "sys/sys_prepack.h"
#include "sys/sys_process.h"
#include "sys/sys_thread.h"

#include "hostile.h"

static void cvars_keep_their_value_under_hostile_text(void) {
    static const char *const names[] = {
        SYS_CVAR_WINDOW_WIDTH, SYS_CVAR_FPS_CAP, SYS_CVAR_VSYNC,          SYS_CVAR_RENDERER,
        SYS_CVAR_ADAPTER,      SYS_CVAR_FS_GAME, SYS_CVAR_NET_NAME,       "g_language",
        "g_baseVersion",       "g_bloodColor",   SYS_CVAR_WORKER_THREADS, SYS_CVAR_BADGE_SEED,
        SYS_CVAR_NET_PORT};
    char wide[600];
    memset(wide, 'a', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    const char *const hostile[] = {wide,
                                   "99999999999999999999",
                                   "-99999999999999999999",
                                   "18446744073709551617",
                                   "4294967297",
                                   "-0x1",
                                   "1.5",
                                   "nan",
                                   "inf",
                                   "-",
                                   "\x7f",
                                   "\x01",
                                   "../..",
                                   ".hidden",
                                   "a/b",
                                   "a\\b",
                                   "a-",
                                   "-a",
                                   "AUTO"};
    for (int cycle = 0; cycle < 3; ++cycle) {
        MoTechCvarRegistry *registry = motech_cvar_registry_create();
        CHECK(registry != nullptr && Sys_CvarsRegister(registry) == MOTECH_OK);
        for (size_t n = 0; n < sizeof names / sizeof *names; ++n) {
            const MoTechCvar *cvar = motech_cvar_find(registry, names[n]);
            CHECK(cvar != nullptr);
            for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i) {
                char before[700];
                (void)snprintf(before, sizeof before, "%s", cvar->string);
                const int rc = motech_cvar_set(registry, names[n], hostile[i]);
                if (rc != MOTECH_OK)
                    CHECK(strcmp(before, cvar->string) == 0);
                /* No numeric setting takes any of these. */
                if (n == 0 || n == 2 || n >= 9)
                    CHECK(rc != MOTECH_OK);
            }
        }
        CHECK(motech_cvar_set(registry, SYS_CVAR_FS_GAME, "../up") != MOTECH_OK);
        CHECK(motech_cvar_set(registry, SYS_CVAR_NET_NAME,
                              wide + sizeof wide - 1 - SYS_NET_NAME_MAX) == MOTECH_OK);
        CHECK(motech_cvar_set(registry, SYS_CVAR_NET_NAME,
                              wide + sizeof wide - 2 - SYS_NET_NAME_MAX) != MOTECH_OK);
        int value = 0;
        CHECK(Sys_CvarInt(registry, "no_such_cvar", &value) == MOTECH_ERR_NOT_FOUND);
        CHECK(Sys_CvarText(registry, "") == nullptr);
        motech_cvar_registry_destroy(registry);
    }
    unsigned hz = 7;
    static const char *const caps[] = {
        "", "1", "100001", "-60", "+60", " 60", "60 ", "6e1", "Auto", "99999999999999999999999999"};
    CHECK(!Sys_FpsCapParse(nullptr, &hz) && hz == 0);
    for (size_t i = 0; i < sizeof caps / sizeof *caps; ++i) {
        hz = 7;
        CHECK(!Sys_FpsCapParse(caps[i], &hz) && hz == 0);
    }
    CHECK(Sys_FpsCapParse("37", &hz) && hz == 37);
    CHECK(Sys_FpsCapParse("984", &hz) && hz == 984);
    CHECK(Sys_FpsCapParse("00000000000000000002", &hz) && hz == 2);
}

static int cheat_on[3];
static int cheat_calls_out_of_range;

static int is_on(int i) {
    cheat_calls_out_of_range += i < 0 || i >= 3;
    return i >= 0 && i < 3 && cheat_on[i];
}

static void set_cheat(int i, int on) {
    cheat_calls_out_of_range += i < 0 || i >= 3;
    if (i >= 0 && i < 3)
        cheat_on[i] = on;
}

static int need(int i) {
    return i;
}

static int total(void) {
    return 1;
}

static int locked(int i) {
    return i > 1;
}

static void unlock_all(void) {}

static void commands_survive_hostile_lines(void) {
    static const SysCheatOps cheats = {3, is_on, set_cheat, need, total, locked, unlock_all};
    static const Com_AwardStore awards;
    MoTechEngine *engine = motech_engine_create(nullptr);
    CHECK(engine != nullptr);
    MoTechConsole *console = motech_engine_console(engine);
    char error[64];
    CHECK(!Sys_CommandsDemo(0, nullptr, error, sizeof error));
    CHECK(!Sys_CommandsDemo(0, nullptr, nullptr, 0));
    SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};
    CHECK(Sys_CommandsRegister(nullptr, &hooks) < 0);
    CHECK(Sys_CommandsRegister(engine, nullptr) < 0);
    SysCheatOps broken = cheats;
    broken.count = 0;
    hooks.cheats = &broken;
    CHECK(Sys_CommandsRegister(engine, &hooks) < 0);
    hooks.cheats = &cheats;
    const size_t builtin = motech_console_command_count(console);
    for (int cycle = 0; cycle < 20; ++cycle) {
        if (Sys_CommandsRegister(engine, &hooks) != MOTECH_OK)
            break; /* an award store with no calls is refused, and leaves nothing behind */
        CHECK(Sys_CommandsRegister(engine, &hooks) < 0);
        static const char *const lines[] = {"cheat on 99999999999999999999",
                                            "cheat on -1",
                                            "cheat on 3",
                                            "cheat toggle 2",
                                            "cheat toggle all",
                                            "cheat off all",
                                            "cheat list extra",
                                            "cheat \"\"",
                                            "cheat on",
                                            "map",
                                            "map \x01",
                                            "players 2147483648",
                                            "bots -2147483649",
                                            "timelimit 1e9",
                                            "matchspec \"",
                                            "demo a b c d e f g h i j",
                                            "endmatch"};
        for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i)
            (void)motech_console_exec(console, lines[i]);
        CHECK(!Sys_CommandsDemo(-1, nullptr, error, sizeof error));
        CHECK(!Sys_CommandsDemo(INT_MAX, nullptr, error, sizeof error));
        CHECK(!Sys_CommandsDemo(1, nullptr, error, sizeof error));
        Sys_CommandsUnregister(engine);
        Sys_CommandsUnregister(engine);
    }
    CHECK(motech_console_command_count(console) == builtin);
    CHECK(cheat_calls_out_of_range == 0);
    motech_engine_destroy(engine);
}

static atomic_uint ran;

static void count_job(void *context) {
    (void)context;
    atomic_fetch_add(&ran, 1u);
}

static void job_pools_cycle_at_every_capacity(void) {
    CHECK(Sys_JobsParseWorkers(nullptr) == SYS_JOBS_AUTO &&
          Sys_JobsParseWorkers("") == SYS_JOBS_AUTO);
    static const char *const automatic[] = {"-2",         "1x", "99999999999999999999",
                                            "2147483648", " ",  "1 "};
    for (size_t i = 0; i < sizeof automatic / sizeof *automatic; ++i)
        CHECK(Sys_JobsParseWorkers(automatic[i]) == SYS_JOBS_AUTO);
    CHECK(Sys_JobsResolveWorkers(INT_MAX, 0) == SYS_JOBS_MAX_WORKERS);
    CHECK(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 0) == 1);
    CHECK(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, UINT_MAX) == SYS_JOBS_MAX_WORKERS);
    CHECK(Sys_JobsResolveWorkers(0, UINT_MAX) == 0);
    CHECK(Sys_JobsCreate(0, SIZE_MAX) == nullptr && Sys_JobsCreate(1, SIZE_MAX / 2) == nullptr);

    CHECK(!Sys_JobsSubmit(nullptr, count_job, nullptr, nullptr));
    CHECK(!Sys_JobsRunOne(nullptr));
    CHECK(Sys_JobsWorkers(nullptr) == 0 && Sys_JobsCapacity(nullptr) == 0 &&
          Sys_JobsQueued(nullptr) == 0);
    CHECK(Sys_JobsGetStats(nullptr).submitted == 0);
    Sys_JobsDestroy(nullptr);
    atomic_store(&ran, 0);
    Sys_JobsSubmitOrRun(nullptr, count_job, nullptr, nullptr);
    Sys_JobsSubmitOrRun(nullptr, nullptr, nullptr, nullptr);
    CHECK(atomic_load(&ran) == 1);

    const unsigned workers[] = {0, 1, 2, UINT_MAX};
    const size_t capacities[] = {0, 1, 3, 256};
    for (int cycle = 0; cycle < 5; ++cycle)
        for (size_t w = 0; w < 4; ++w)
            for (size_t c = 0; c < 4; ++c) {
                Sys_Jobs *jobs = Sys_JobsCreate(workers[w], capacities[c]);
                CHECK(jobs != nullptr && Sys_JobsWorkers(jobs) <= SYS_JOBS_MAX_WORKERS);
                CHECK(!Sys_JobsSubmit(jobs, nullptr, nullptr, nullptr));
                Sys_JobFence fence = {0};
                atomic_store(&ran, 0);
                Sys_JobsWait(jobs, &fence);
                for (int i = 0; i < 20; ++i)
                    Sys_JobsSubmitOrRun(jobs, count_job, nullptr, &fence);
                Sys_JobsWait(jobs, &fence);
                CHECK(Sys_JobFenceDone(&fence) && atomic_load(&ran) == 20);
                (void)Sys_JobsSubmit(jobs, count_job, nullptr, nullptr);
                Sys_JobsDestroy(jobs);
                CHECK(atomic_load(&ran) == 21);
            }
}

static void perf_log_takes_broken_status_and_clocks(void) {
    unsigned long long rss = 0, peak = 0;
    static const char *const refused[] = {"",
                                          "VmRSS:",
                                          "VmRSS: -1 kB\nVmHWM: 1",
                                          "VmRSS:\n5\nVmHWM: 1",
                                          "VmRSS: 99999999999999999999999\nVmHWM: 1",
                                          "VmRSS: 1\n",
                                          "VmHWM: 1\n"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        char *copy = hostile_exact(refused[i], strlen(refused[i]) + 1);
        CHECK(!Sys_PerfParseStatus(copy, &rss, &peak));
        free(copy);
    }
    CHECK(!Sys_PerfParseStatus(nullptr, &rss, &peak));
    CHECK(!Sys_PerfParseStatus("x", nullptr, &peak) && !Sys_PerfParseStatus("x", &rss, nullptr));
    CHECK(Sys_PerfParseStatus("VmRSS:\t18446744073709551615\nVmHWM:0", &rss, &peak) && peak == 0);
    for (int cycle = 0; cycle < 100; ++cycle) {
        Sys_PerfSet(true);
        CHECK(Sys_PerfEnabled());
        Sys_PerfNotePicture(nullptr);
        const SysPerfPicture huge = {SIZE_MAX, SIZE_MAX, SIZE_MAX, SIZE_MAX};
        Sys_PerfNotePicture(&huge);
        Sys_PerfFrame(UINT64_MAX);
        Sys_PerfFrame(0); /* the clock stepped back */
        Sys_PerfFrame(0);
        if (cycle < 2)
            Sys_PerfFrame(UINT64_MAX);
        Sys_PerfSet(false);
        CHECK(!Sys_PerfEnabled());
        Sys_PerfFrame(1);
        Sys_PerfNotePicture(&huge);
    }
}

static void prepack_takes_odd_sizes_and_strings(void) {
    char out[8] = "keep";
    Sys_PrepackAscii(nullptr, 8, "x");
    Sys_PrepackAscii(out, 0, "x");
    CHECK(strcmp(out, "keep") == 0);
    Sys_PrepackAscii(out, 1, "x");
    CHECK(out[0] == '\0');
    Sys_PrepackAscii(out, sizeof out, nullptr);
    CHECK(out[0] == '\0');
    Sys_PrepackAscii(out, sizeof out, "a\t\r\n\x80\x7f\0hidden");
    CHECK(strcmp(out, "a  \n??") == 0);
    Sys_PrepackAscii(out, sizeof out, "0123456789");
    CHECK(strcmp(out, "0123456") == 0);
    const float ranges[] = {-INFINITY, -1.0f, 0.0f, FLT_TRUE_MIN, 1.0f, FLT_MAX};
    for (size_t i = 0; i < sizeof ranges / sizeof *ranges; ++i)
        for (int sample = -1; sample <= 256; sample += 1) {
            const float alpha = Sys_PrepackSdfAlpha((float)sample, ranges[i]);
            CHECK(alpha >= 0.0f && alpha <= 1.0f);
        }

    SysPrepackScreen screen = {.title = "T", .primary = "OK"};
    SysPrepackInput input = {.focus = 0, .hover = -1};
    SysPrepackFrame frame;
    char error[160];
    uint8_t one[4] = {0};
    const uint32_t refused[][2] = {
        {0, 0}, {1, 1}, {63, 64}, {64, 63}, {32769, 64}, {64, 32769}, {UINT32_MAX, UINT32_MAX}};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        CHECK(!Sys_PrepackRender(one, refused[i][0], refused[i][1], &screen, &input, &frame, error,
                                 sizeof error));
    CHECK(!Sys_PrepackRender(one, 1, 1, &screen, &input, &frame, nullptr, 0));
    CHECK(!Sys_PrepackRender(nullptr, 64, 64, &screen, &input, &frame, error, sizeof error));
    CHECK(!Sys_PrepackRender(one, 64, 64, nullptr, &input, &frame, error, sizeof error));
    CHECK(!Sys_PrepackRender(one, 64, 64, &screen, nullptr, &frame, error, sizeof error));
    CHECK(!Sys_PrepackRender(one, 64, 64, &screen, &input, nullptr, error, sizeof error));

    char words[1200];
    for (size_t i = 0; i < sizeof words - 1; ++i)
        memcpy(&words[i], i % 97 == 96 ? "\n" : (i % 11 == 10 ? " " : "W"), 1);
    words[sizeof words - 1] = '\0';
    const uint32_t sizes[][2] = {{64, 64}, {1337, 777}, {419, 1999}, {4096, 64}, {64, 4096}};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        uint8_t *rgba = malloc((size_t)sizes[i][0] * sizes[i][1] * 4u);
        CHECK(rgba != nullptr);
        screen = (SysPrepackScreen){.title = "", .primary = "", .secondary = "", .body = "\n\n\n"};
        CHECK(Sys_PrepackRender(rgba, sizes[i][0], sizes[i][1], &screen, &input, &frame, error,
                                sizeof error));
        CHECK(frame.button_count == 2 && frame.glyphs_drawn == frame.glyphs_expected);
        screen = (SysPrepackScreen){.title = words,
                                    .body = words,
                                    .detail = "NoSpacesAtAllNoSpacesAtAllNoSpaces",
                                    .notice = "   ",
                                    .primary = "Primary",
                                    .hint = "hint",
                                    .error = true};
        input.focus = INT_MAX;
        input.hover = INT_MIN;
        (void)Sys_PrepackRender(rgba, sizes[i][0], sizes[i][1], &screen, &input, &frame, error,
                                sizeof error);
        screen.body = "tab\there";
        CHECK(!Sys_PrepackRender(rgba, sizes[i][0], sizes[i][1], &screen, &input, &frame, error,
                                 sizeof error));
        CHECK(error[0] != '\0');
        free(rgba);
    }
}

static void prepack_input_ignores_broken_events(void) {
    SysPrepackFrame frame = {.button = {{0, 0, 10, 10}, {20, 0, 10, 10}}, .button_count = SIZE_MAX};
    SysPrepackInput input = {.focus = 0, .hover = -1};
    CHECK(Sys_PrepackHit(nullptr, 0.0f, 0.0f) == -1);
    const float bad[] = {NAN, INFINITY, -INFINITY, FLT_MAX, -1.0f};
    for (size_t i = 0; i < 5; ++i)
        CHECK(Sys_PrepackHit(&frame, bad[i], 0.0f) == -1 &&
              Sys_PrepackHit(&frame, 0.0f, bad[i]) == -1);
    CHECK(Sys_PrepackEvent(nullptr, &frame, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE);
    SDL_Event event = {0};
    CHECK(Sys_PrepackEvent(&event, nullptr, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE);
    CHECK(Sys_PrepackEvent(&event, &frame, nullptr, 1.0f, 1.0f) == SYS_PREPACK_NONE);
    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.x = 5.0f;
    event.button.y = 5.0f;
    CHECK(Sys_PrepackEvent(&event, &frame, &input, NAN, 1.0f) == SYS_PREPACK_NONE);
    CHECK(Sys_PrepackEvent(&event, &frame, &input, 0.0f, 0.0f) == SYS_PREPACK_PRIMARY);
    uint32_t state = 3;
    for (int i = 0; i < 20000; ++i) {
        memset(&event, 0, sizeof event);
        event.type = hostile_next(&state) % 0x900u;
        const SysPrepackAction action = Sys_PrepackEvent(&event, &frame, &input, 1.0f, 1.0f);
        CHECK(action >= SYS_PREPACK_NONE && action <= SYS_PREPACK_CANCEL);
    }
}

static int platform_calls;

static void live_apply_refuses_without_settings(void) {
    SysDisplay display;
    SysPresentation presentation;
    SysLiveAudio audio;
    CHECK(!SysLive_ReadDisplay(nullptr, &display) &&
          !SysLive_ReadPresentation(nullptr, &presentation));
    CHECK(!SysLive_ReadAudio(nullptr, &audio));
    MoTechCvarRegistry *empty = motech_cvar_registry_create();
    CHECK(empty != nullptr);
    CHECK(!SysLive_ReadDisplay(empty, &display) && !SysLive_ReadPresentation(empty, &presentation));
    CHECK(!SysLive_ReadAudio(empty, &audio));
    SysLivePlatform platform = {0}; /* never called: every domain stops at its missing cvars */
    char error[64];
    for (int domain = 0; domain <= SYS_LIVE_DOMAIN_COUNT; ++domain) {
        error[0] = '\0';
        CHECK(!SysLive_Apply(&platform, (SysLiveDomain)domain, empty, error, sizeof error));
        CHECK(error[0] != '\0' && memchr(error, '\0', sizeof error) != nullptr);
        CHECK(!SysLive_Apply(&platform, (SysLiveDomain)domain, empty, nullptr, 0));
    }
    CHECK(!SysLive_Apply(nullptr, SYS_LIVE_AUDIO, empty, error, 1) && error[0] == '\0');
    CHECK(!SysLive_Apply(&platform, SYS_LIVE_AUDIO, nullptr, error, sizeof error));
    CHECK(platform_calls == 0);
    motech_cvar_registry_destroy(empty);
}

static int return_seven(void *context) {
    (void)context;
    return 7;
}

static void threads_and_fences_cycle(void) {
    CHECK(Sys_ThreadStart("x", nullptr, nullptr) == nullptr);
    CHECK(Sys_ThreadJoin(nullptr) == 0);
    CHECK(Sys_CpuCount() >= 1);
    Sys_MutexDestroy(nullptr);
    Sys_CondDestroy(nullptr);
    CHECK(!Sys_FenceInit(nullptr, 0));
    Sys_FenceClose(nullptr);
    char name[300];
    memset(name, 'n', sizeof name - 1);
    name[sizeof name - 1] = '\0';
    for (int cycle = 0; cycle < 50; ++cycle) {
        Sys_Thread *thread =
            Sys_ThreadStart((cycle % 2) != 0 ? name : nullptr, return_seven, nullptr);
        CHECK(thread != nullptr && Sys_ThreadJoin(thread) == 7);
        Sys_Fence fence;
        CHECK(Sys_FenceInit(&fence, UINT64_MAX - 1));
        CHECK(Sys_FenceWaitFor(&fence, 0, 0));
        CHECK(!Sys_FenceWaitFor(&fence, UINT64_MAX, 0));
        Sys_FenceSignal(&fence, UINT64_MAX);
        Sys_FenceSignal(&fence, 0);
        CHECK(Sys_FenceValue(&fence) == UINT64_MAX && Sys_FenceReached(&fence, UINT64_MAX));
        Sys_FenceWait(&fence, UINT64_MAX);
        Sys_FenceClose(&fence);
        Sys_FenceClose(&fence);
    }
}

static void quit_wake_cycles(void) {
    Sys_WakeReset();
    for (int cycle = 0; cycle < 100; ++cycle) {
        CHECK(!Sys_WakeRequested());
        CHECK(Sys_WakeInstall() == 0);
        CHECK(Sys_WakeFd() >= 0);
        Sys_SleepUntil(0);
        Sys_WakeRequest();
        Sys_WakeRequest();
        CHECK(Sys_WakeRequested());
        Sys_SleepUntil(UINT64_MAX); /* a quit that was asked ends any sleep */
        Sys_WakeReset();
        CHECK(Sys_WakeFd() == -1);
        Sys_WakeReset();
    }
}

int main(void) {
    cvars_keep_their_value_under_hostile_text();
    commands_survive_hostile_lines();
    job_pools_cycle_at_every_capacity();
    perf_log_takes_broken_status_and_clocks();
    prepack_takes_odd_sizes_and_strings();
    prepack_input_ignores_broken_events();
    live_apply_refuses_without_settings();
    threads_and_fences_cycle();
    quit_wake_cycles();
    puts("hostile sys passed: 9 groups");
    return 0;
}
