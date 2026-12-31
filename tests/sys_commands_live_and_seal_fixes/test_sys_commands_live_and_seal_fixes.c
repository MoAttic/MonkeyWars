/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Regressions of the prepack screen and the performance log, and edge cases of the other sys units.
 * SDL is faked over
 * --wrap while `faking` is set, so the screens run with no window, gamepad or dialog. */
#include "motech/status.h"
#include "packaging/native/inst.h"
#include "qcommon/com_format.h"
#include "sys/sys_boot_font.h"
#include "sys/sys_commands.h"
#include "sys/sys_crash.h"
#include "sys/sys_cvars.h"
#include "sys/sys_first_run.h"
#include "sys/sys_frame.h"
#include "sys/sys_live.h"
#include "sys/sys_noise_seed.h"
#include "sys/sys_options.h"
#include "sys/sys_perf.h"
#include "sys/sys_prepack.h"
#include "sys/sys_public.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void check(bool condition, const char *description) {
    if (!condition) {
        (void)fprintf(stderr, "FAIL: %s\n", description);
        ++failures;
    }
}

/* ---- Faked SDL ---- */

enum { STEPS = 64, PAD_IDS = 32 };

/* One wait of the screen: the event it answers and the video size from then on. */
typedef struct Step {
    SDL_Event event;
    uint32_t width, height;
} Step;

static bool faking;
static Step steps[STEPS];
static size_t step_count, step_at;
static uint32_t video_width, video_height;
static int opens[PAD_IDS], closes[PAD_IDS];
static char pad_tokens[PAD_IDS];
static const char *picked_file;

#define FAKE(type, symbol, ...)                                                                    \
    type real_##symbol(__VA_ARGS__) __asm__("__real_" #symbol);                                    \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                    \
    type fake_##symbol(__VA_ARGS__)

FAKE(SDL_Window *, Sys_Window, void) {
    static char window;
    return faking ? (SDL_Window *)(void *)&window : real_Sys_Window();
}
FAKE(bool, Sys_VideoSize, uint32_t *width, uint32_t *height) {
    if (!faking)
        return real_Sys_VideoSize(width, height);
    *width = video_width;
    *height = video_height;
    return true;
}
/* A device whose largest picture edge is past every size here. */
FAKE(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    if (!faking)
        return real_Sys_GetDisplayInfo(info);
    *info = (Sys_DisplayInfo){.max_texture = 16384u};
    return true;
}
FAKE(bool, Sys_VideoPresentRgba, const uint8_t *rgba, uint32_t width, uint32_t height) {
    return faking ? rgba != nullptr : real_Sys_VideoPresentRgba(rgba, width, height);
}
FAKE(bool, SDL_GetWindowSize, SDL_Window *window, int *width, int *height) {
    return faking ? false : real_SDL_GetWindowSize(window, width, height);
}
FAKE(SDL_InitFlags, SDL_WasInit, SDL_InitFlags flags) {
    return faking ? flags : real_SDL_WasInit(flags);
}
FAKE(SDL_JoystickID *, SDL_GetGamepads, int *count) {
    if (!faking)
        return real_SDL_GetGamepads(count);
    *count = 0;
    return nullptr;
}
FAKE(SDL_Gamepad *, SDL_OpenGamepad, SDL_JoystickID id) {
    if (!faking)
        return real_SDL_OpenGamepad(id);
    if (id >= PAD_IDS)
        return nullptr;
    ++opens[id];
    return (SDL_Gamepad *)(void *)&pad_tokens[id];
}
FAKE(void, SDL_CloseGamepad, SDL_Gamepad *pad) {
    if (!faking) {
        real_SDL_CloseGamepad(pad);
        return;
    }
    ++closes[(const char *)(void *)pad - pad_tokens];
}
FAKE(SDL_JoystickID, SDL_GetGamepadID, SDL_Gamepad *pad) {
    return faking ? (SDL_JoystickID)((const char *)(void *)pad - pad_tokens)
                  : real_SDL_GetGamepadID(pad);
}
/* A script that runs out answers a quit, so no screen waits forever. */
FAKE(bool, SDL_WaitEventTimeout, SDL_Event *event, Sint32 timeout) {
    if (!faking)
        return real_SDL_WaitEventTimeout(event, timeout);
    if (step_at >= step_count) {
        *event = (SDL_Event){.type = SDL_EVENT_QUIT};
        return true;
    }
    const Step *step = &steps[step_at++];
    *event = step->event;
    video_width = step->width;
    video_height = step->height;
    return true;
}
FAKE(bool, SDL_PollEvent, SDL_Event *event) {
    return faking ? false : real_SDL_PollEvent(event);
}
FAKE(void, SDL_ShowOpenFileDialog, SDL_DialogFileCallback callback, void *userdata,
     SDL_Window *window, const SDL_DialogFileFilter *filters, int count, const char *location,
     bool many) {
    if (!faking) {
        real_SDL_ShowOpenFileDialog(callback, userdata, window, filters, count, location, many);
        return;
    }
    const char *list[] = {picked_file, nullptr};
    callback(userdata, list, 0);
}

static void script_start(uint32_t width, uint32_t height) {
    faking = true;
    step_count = step_at = 0;
    video_width = width;
    video_height = height;
    memset(opens, 0, sizeof opens);
    memset(closes, 0, sizeof closes);
}

static void script(SDL_Event event, uint32_t width, uint32_t height) {
    if (step_count < STEPS)
        steps[step_count++] = (Step){event, width, height};
}

static SDL_Event key(SDL_Keycode code) {
    SDL_Event event = {.type = SDL_EVENT_KEY_DOWN};
    event.key.key = code;
    return event;
}

static SDL_Event pad_event(uint32_t type, SDL_JoystickID id) {
    SDL_Event event = {.type = type};
    event.gdevice.which = id;
    return event;
}

static const SysPrepackScreen small_screen = {
    .title = "Data", .primary = "Go", .secondary = "Quit"};

/* ---- Regressions ---- */

/* A window resized below the smallest frame waits to grow again, and nothing unseen is activated
 * meanwhile. */
static void tiny_window_waits(void) {
    static const uint32_t tiny[][2] = {{1, 1}, {63, 777}, {1337, 1}};
    for (size_t i = 0; i < sizeof tiny / sizeof *tiny; ++i) {
        script_start(tiny[i][0], tiny[i][1]);
        script(key(SDLK_RETURN), tiny[i][0], tiny[i][1]);
        script(pad_event(SDL_EVENT_USER, 0), 64, 64);
        script(key(SDLK_RETURN), 64, 64);
        check(Sys_PrepackShow(&small_screen) == SYS_PREPACK_PRIMARY && step_at == 3,
              "a tiny window waits for a drawable size");
    }
    script_start(1, 1);
    script(key(SDLK_ESCAPE), 1, 1);
    check(Sys_PrepackShow(&small_screen) == SYS_PREPACK_CANCEL && step_at == 1,
          "a tiny window can still be cancelled");
    faking = false;
}

/* Twelve pads plugged and pulled one after another are all opened, and every handle is closed. */
static void replugged_pads_open(void) {
    script_start(64, 64);
    for (SDL_JoystickID id = 1; id <= 12; ++id) {
        script(pad_event(SDL_EVENT_GAMEPAD_ADDED, id), 64, 64);
        script(pad_event(SDL_EVENT_GAMEPAD_ADDED, id), 64, 64);
        script(pad_event(SDL_EVENT_GAMEPAD_REMOVED, id), 64, 64);
    }
    check(Sys_PrepackShow(&small_screen) == SYS_PREPACK_CANCEL, "the script ends with a quit");
    bool all = true, once = true;
    for (int id = 1; id <= 12; ++id) {
        all = all && opens[id] > 0;
        once = once && opens[id] == 1 && closes[id] == 1;
    }
    check(all, "a replugged gamepad opens");
    check(once, "each gamepad is held once and closed once");
    faking = false;
}

static void coverage_is_finite(void) {
    check(Sys_PrepackSdfAlpha(NAN, 4.0f) == 0.0f, "a NaN sample covers nothing");
    check(Sys_PrepackSdfAlpha(128.0f, INFINITY) == 0.0f,
          "an infinite range at the edge covers nothing");
    check(Sys_PrepackSdfAlpha(200.0f, NAN) == 1.0f && Sys_PrepackSdfAlpha(20.0f, NAN) == 0.0f,
          "a NaN range is a hard edge");
}

/* Runs the frames and returns what the log printed. */
static void perf_log(const uint64_t *fast, size_t fast_count, uint64_t last_ns, char *text,
                     size_t capacity) {
    FILE *log = tmpfile();
    const int saved = dup(STDERR_FILENO);
    text[0] = '\0';
    if (!log || saved < 0 || dup2(fileno(log), STDERR_FILENO) < 0) {
        check(false, "stderr is captured");
        if (log && fclose(log) != 0)
            perror("fclose");
        if (saved >= 0)
            (void)close(saved);
        return;
    }
    Sys_PerfSet(true);
    Sys_PerfFrame(0);
    for (size_t i = 0; i < fast_count; ++i)
        Sys_PerfFrame(*fast * (i + 1));
    Sys_PerfFrame(last_ns);
    Sys_PerfSet(false);
    if (fflush(stderr) != 0)
        perror("fflush");
    (void)dup2(saved, STDERR_FILENO);
    (void)close(saved);
    if (fseek(log, 0, SEEK_SET) == 0)
        text[fread(text, 1, capacity - 1, log)] = '\0';
    if (fclose(log) != 0)
        perror("fclose");
}

static void worst_frame_past_the_samples(void) {
    const uint64_t fast = 1000;
    char text[1024];
    perf_log(&fast, 17000, UINT64_C(1016000000), text, sizeof text);
    check(strstr(text, "pictures=17001 ") && strstr(text, "ms_max=999.00 "),
          "a late slow frame is the maximum");
    static const unsigned rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const uint64_t period = (UINT64_C(1000000000) + rates[i] - 1) / rates[i];
        perf_log(&period, rates[i] - 1, period * rates[i], text, sizeof text);
        check(strstr(text, "perf: t=1 ") != nullptr, "one line a second at an odd rate");
    }
    perf_log(&fast, 0, UINT64_MAX, text, sizeof text);
    check(strstr(text, "ms_max=4294967.29 ") != nullptr,
          "a frame past 32 bits of microseconds is held");
    unsigned long long rss = 0, peak = 0;
    check(!Sys_PerfParseStatus("VmRSS: -1\nVmHWM: 2", &rss, &peak) &&
              !Sys_PerfParseStatus("", &rss, &peak) &&
              !Sys_PerfParseStatus("VmRSS: 99999999999999999999999\nVmHWM: 2", &rss, &peak),
          "malformed memory lines are refused");
}

/* ---- Edge cases ---- */

static int import_calls;

static bool import_refuses(const char *path, char *err, size_t err_cap, void *ctx) {
    (void)ctx;
    ++import_calls;
    check(!strcmp(path, "/roms/a b.z64"), "the picked path is passed on");
    Com_Text(err, err_cap, "bad \x01\xff rom");
    return false;
}

static void first_run_and_dialogs(void) {
    char long_path[5000];
    memset(long_path, 'a', sizeof long_path - 1);
    long_path[sizeof long_path - 1] = '\0';
    char out[64] = "x";
    script_start(64, 64);
    picked_file = long_path;
    check(!Sys_PickRomDialog(out, sizeof out) && !out[0], "an overlong picked path is refused");
    picked_file = "/roms/a b.z64";
    check(!Sys_PickRomDialog(out, 4) && !out[0], "a path past the buffer is refused");
    check(!Sys_PickRomDialog(nullptr, 8) && !Sys_PickRomDialog(out, 0), "no room for a path");
    Sys_DialogsRefuse(true);
    check(!Sys_PickRomDialog(out, sizeof out), "refused dialogs stay closed");
    Sys_DialogsRefuse(false);
    static const InstDump dumps[] = {{.label = "USA v1.1", .cart = "NRWE", .supported = true}};
    check(Sys_FirstRunPromptRom(dumps, 1, nullptr, nullptr, nullptr) == SYS_FIRST_RUN_FAILED, "no import call");
    script_start(64, 64);
    script(key(SDLK_RETURN), 64, 64);
    script(key(SDLK_ESCAPE), 64, 64);
    check(Sys_FirstRunPromptRom(dumps, 1, "bad\x02", import_refuses, nullptr) == SYS_FIRST_RUN_LEFT &&
              import_calls == 1,
          "a refused rom returns to the screen and cancel leaves the first run");
    faking = false;
}

static int cheats_set;

static int no_cheat(int index) {
    (void)index;
    return 0;
}
static void set_cheat(int index, int on) {
    (void)index, (void)on;
    ++cheats_set;
}
static int earned(void) {
    return 0;
}
static void unlock_all(void) {}
static bool absent(void *context, int profile) {
    (void)context, (void)profile;
    return false;
}
static bool get_award(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context, (void)profile, (void)bank, (void)index;
    return false;
}
static void set_award(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context, (void)profile, (void)bank, (void)index, (void)on;
}
static void quiet(void *user, const char *text) {
    (void)user, (void)text;
}

static void hostile_commands(void) {
    const SysCheatOps cheats = {3, no_cheat, set_cheat, no_cheat, earned, no_cheat, unlock_all};
    const Com_AwardStore awards = {absent, get_award, set_award};
    const SysCommandHooks hooks = {.awards = &awards, .cheats = &cheats};
    MoTechEngine *engine = motech_engine_create(nullptr);
    if (!engine) {
        check(false, "engine");
        return;
    }
    MoTechConsole *console = motech_engine_console(engine);
    motech_console_set_output(console, quiet, nullptr);
    check(Sys_CommandCvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "the launch cvars register");
    for (int round = 0; round < 2; ++round) {
        check(Sys_CommandsRegister(engine, &hooks) == MOTECH_OK,
              "the commands register again after a removal");
        static const char *const lines[] = {
            "cheat on -1", "cheat on 3", "cheat on 99999999999999999999",
            "cheat on 1x", "cheat on",   "cheat bogus \x01\x7f"};
        for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i)
            (void)motech_console_exec(console, lines[i]);
        check(cheats_set == 0, "no cheat is set by a malformed line");
        Sys_CommandsUnregister(engine);
    }
    motech_engine_destroy(engine);
}

static void hostile_files(void) {
    char folder[] = "/tmp/sys_fixes_XXXXXX";
    if (!mkdtemp(folder)) {
        check(false, "temporary folder");
        return;
    }
    char path[128];
    Com_Text(path, sizeof path, "%s/file", folder);
    size_t size = 9;
    char bytes[4];
    check(Sys_WriteFile(path, "abcd", 4) && !Sys_ReadFile(path, bytes, 3, &size) && !size,
          "a file past the buffer is refused");
    check(Sys_ReadFile(path, bytes, sizeof bytes, &size) && size == 4, "the whole file is read");
    check(!Sys_ReadFile(folder, bytes, sizeof bytes, &size) && !Sys_LoadFile(folder, 100, &size),
          "a folder is no file");
    check(!Sys_LoadFile(path, 3, &size) && !size && !Sys_LoadFile("", 100, &size),
          "past the maximum or no name");
    char long_path[SYS_PATH_SIZE + 16];
    memset(long_path, 'a', sizeof long_path - 1);
    long_path[sizeof long_path - 1] = '\0';
    check(!Sys_WriteFile(long_path, "a", 1) && !Sys_WriteFile("", "a", 1) &&
              !Sys_WriteFile(path, nullptr, 1),
          "hostile writes are refused");
    /* Values outside the enum on purpose, read at run time. */
    const int below = (int)strtol("-1", nullptr, 10), above = (int)strtol("2", nullptr, 10);
    check(Sys_UserPath((Sys_PathKind)below) == nullptr &&
              Sys_UserPath((Sys_PathKind)above) == nullptr,
          "no such folder");
    (void)unlink(path);
    (void)rmdir(folder);
}

static bool apply_live(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars,
                       char *error, size_t capacity) {
    (void)user, (void)domain, (void)cvars, (void)error, (void)capacity;
    return true;
}

static void live_and_crash(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    static SysLive live;
    if (!cvars || Sys_CvarsRegister(cvars) != MOTECH_OK ||
        !SysLive_Init(&live, cvars, apply_live, nullptr)) {
        check(false, "live seam");
        return;
    }
    char long_value[SYS_LIVE_TEXT + 1];
    memset(long_value, 'a', SYS_LIVE_TEXT);
    long_value[SYS_LIVE_TEXT] = '\0';
    check(!SysLive_SetGood(&live, SYS_CVAR_ADAPTER, long_value) &&
              !SysLive_SetGood(&live, "no_such", "1"),
          "no rollback value is cut");
    const int outside = (int)strtol("-1", nullptr, 10);
    SysLive_MarkDirty(&live, (SysLiveDomain)outside);
    SysLive_MarkDirty(&live, SYS_LIVE_DOMAIN_COUNT);
    check(SysLive_Reconcile(&live) == 0 &&
              !strcmp(SysLive_DomainName((SysLiveDomain)outside), "Unknown"),
          "a domain outside the list does nothing");

    char dump[8];
    const size_t used = Sys_CrashFormatCvars(cvars, dump, sizeof dump);
    check(used < sizeof dump && strlen(dump) == used, "a short dump keeps whole lines");
    check(Sys_CrashFormatCvars(nullptr, dump, sizeof dump) == 0 && !dump[0] &&
              Sys_CrashFormatCvars(cvars, dump, 0) == 0,
          "no registry or no room");
    motech_cvar_registry_destroy(cvars);
}

static void boot_font_seed_and_frame(void) {
    static uint8_t atlas[161 * 6 * 4];
    static uint8_t widths[SYS_BOOT_FONT_COUNT];
    check(!Sys_BootFontSet(atlas, 17, 6, widths) && !Sys_BootFontSet(atlas, 1, 1, widths) &&
              !Sys_BootFontGet(),
          "an atlas of part cells is refused");
    check(Sys_BootFontSet(atlas, 160, 6, widths) && Sys_BootFontGet(), "cells as wide as the space are held");
    Sys_BootFontRelease();
    Sys_BootFontRelease();
    check(!Sys_BootFontGet(), "released");

    Sys_NoiseSeedSet(UINT32_MAX);
    check(Sys_NoiseSeed() == SYS_NOISE_SEED_RANGE - 1, "the seed stays below its range");

    SysDisplay display = {.width = 419, .height = 1999}, effective;
    SysPresentation presentation = {0}, applied;
    SysFrameCaps caps;
    char error[64] = "";
    check(!Sys_FrameDisplayApply(&display, &effective, error, sizeof error) && error[0] &&
              !Sys_FramePresentationApply(&presentation, &applied, error, sizeof error) &&
              !Sys_FrameCaps(&caps),
          "a closed window takes nothing");
}

int main(void) {
    tiny_window_waits();
    replugged_pads_open();
    coverage_is_finite();
    worst_frame_past_the_samples();
    first_run_and_dialogs();
    hostile_commands();
    hostile_files();
    live_and_crash();
    boot_font_seed_and_frame();
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
