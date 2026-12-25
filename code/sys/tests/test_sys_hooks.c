/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Sys video settings and the event hook, with no window and no device: the brightness range and its getter, the
 * texture filter a pass is sampled with, the render target scale filter, the three window modes as SDL is told them, and
 * Sys_SetEventHook seeing every event Sys_PollInput pumps, in order, until it is removed. An offscreen start picks its
 * audio driver too. */
#include "sys/sys_local.h"
#include "sys/sys_video_policy.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;
static void check(bool ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

/* Values that name no enumerator, to prove that the setters refuse them. */
static Sys_TextureFilter filter_of(int value) {
    Sys_TextureFilter filter;
    static_assert(sizeof filter == sizeof value);
    memcpy(&filter, &value, sizeof filter);
    return filter;
}
static Sys_WindowMode window_mode_of(int value) {
    Sys_WindowMode mode;
    static_assert(sizeof mode == sizeof value);
    memcpy(&mode, &value, sizeof mode);
    return mode;
}

static void test_brightness(void) {
    check(Sys_GetBrightness() == 1.0f, "brightness starts neutral");
    check(Sys_SetBrightness(0.0f) && Sys_GetBrightness() == 0.0f, "zero brightness is black and taken");
    check(Sys_SetBrightness(4.0f) && Sys_GetBrightness() == 4.0f, "the top of the range is taken");
    check(Sys_SetBrightness(1.5f) && Sys_GetBrightness() == 1.5f, "1.5 taken");
    check(!Sys_SetBrightness(4.01f) && Sys_GetBrightness() == 1.5f, "above the range is refused and keeps the value");
    check(!Sys_SetBrightness(-0.01f) && Sys_GetBrightness() == 1.5f, "below zero is refused and keeps the value");
    check(!Sys_SetBrightness(NAN) && !Sys_SetBrightness(INFINITY) && Sys_GetBrightness() == 1.5f,
          "not finite is refused and keeps the value");
    check(Sys_SetBrightness(1.0f) && Sys_GetBrightness() == 1.0f, "back to neutral");
}

static void test_filters(void) {
    check(Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_HARDWARE, "the filter starts on hardware");
    check(Sys_SetTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT) && Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_THREE_POINT,
          "three point taken");
    check(!Sys_SetTextureFilter(filter_of(3)) && !Sys_SetTextureFilter(filter_of(-1)) &&
              Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_THREE_POINT,
          "a value that is no filter is refused and keeps the setting");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT, R_TEXFILTER_HARDWARE) == R_TEXFILTER_THREE_POINT,
          "a pass on hardware takes the chosen filter");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT, R_TEXFILTER_POINT) == R_TEXFILTER_POINT,
          "a pass that names point keeps it");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_POINT, R_TEXFILTER_THREE_POINT) == R_TEXFILTER_THREE_POINT,
          "a pass that names three point keeps it");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_HARDWARE, R_TEXFILTER_HARDWARE) == R_TEXFILTER_HARDWARE,
          "hardware on both stays hardware");
    check(Sys_SetTextureFilter(SYS_TEXTURE_FILTER_HARDWARE), "back to hardware");

    check(Sys_GetWorldSmooth(), "the world starts smooth");
    check(Sys_ScaleLinear(false, true), "a scaled target is linear when smooth");
    check(!Sys_ScaleLinear(false, false), "a scaled target keeps hard pixels when not smooth");
    check(!Sys_ScaleLinear(true, true) && !Sys_ScaleLinear(true, false), "an equal size is copied as it is");
    Sys_SetWorldSmooth(false);
    check(!Sys_GetWorldSmooth(), "world smooth off is read back");
    Sys_SetWorldSmooth(true);
    check(Sys_GetWorldSmooth(), "world smooth on is read back");
}

static void test_window_modes(void) {
    Sys_WindowPlan plan;
    check(Sys_WindowPlanFor(SYS_WINDOW_WINDOWED, &plan) && !plan.fullscreen && !plan.exclusive, "windowed leaves fullscreen");
    check(Sys_WindowPlanFor(SYS_WINDOW_BORDERLESS, &plan) && plan.fullscreen && !plan.exclusive,
          "borderless is the desktop fullscreen with no display mode of its own");
    check(Sys_WindowPlanFor(SYS_WINDOW_FULLSCREEN, &plan) && plan.fullscreen && plan.exclusive,
          "fullscreen holds a display mode");
    check(!Sys_WindowPlanFor(window_mode_of(3), &plan) && !Sys_WindowPlanFor(window_mode_of(-1), &plan),
          "a value that is no mode has no plan");
    check(Sys_WindowModeOf(false, false) == SYS_WINDOW_WINDOWED && Sys_WindowModeOf(false, true) == SYS_WINDOW_WINDOWED,
          "not fullscreen reads as windowed");
    check(Sys_WindowModeOf(true, false) == SYS_WINDOW_BORDERLESS, "fullscreen with no mode reads as borderless");
    check(Sys_WindowModeOf(true, true) == SYS_WINDOW_FULLSCREEN, "fullscreen with a mode reads as fullscreen");
    /* The three modes keep the order of the options screen (WIN_WINDOWED, UI_WIN_BORDERLESS, WIN_FULLSCREEN). */
    check(SYS_WINDOW_WINDOWED == 0 && SYS_WINDOW_BORDERLESS == 1 && SYS_WINDOW_FULLSCREEN == 2, "mode values");
    Sys_DisplayRequest request = {.mode = SYS_WINDOW_BORDERLESS};
    char error[128];
    float scale = 0.0f;
    check(!Sys_ApplyDisplay(&request, &scale, error, sizeof error) && error[0], "no window refuses a display change with its text");
}

typedef struct {
    Uint32 types[16];
    int count;
} Seen;
static void hook(void *context, const SDL_Event *event) {
    Seen *seen = context;
    if (seen->count < 16)
        seen->types[seen->count] = event->type;
    ++seen->count;
}
static void push(Uint32 type) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = type;
    if (!SDL_PushEvent(&event))
        (void)fprintf(stderr, "push %u: %s\n", (unsigned)type, SDL_GetError());
}

static void test_event_hook(void) {
    if (!SDL_Init(SDL_INIT_EVENTS)) {
        check(false, "SDL events start");
        return;
    }
    sys_window = (SDL_Window *)(uintptr_t)8; /* never touched: the keyboard focus is none */
    Sys_Input input;
    while (SDL_PollEvent(&(SDL_Event){0})) {
    }
    Seen seen = {0};
    Sys_SetEventHook(hook, &seen);
    push(SDL_EVENT_KEY_DOWN);
    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    push(SDL_EVENT_GAMEPAD_BUTTON_DOWN);
    push(SDL_EVENT_WINDOW_RESIZED);
    push(SDL_EVENT_QUIT);
    check(Sys_PollInput(&input), "poll answers");
    check(seen.count == 5, "the hook sees every pumped event");
    check(seen.types[0] == SDL_EVENT_KEY_DOWN && seen.types[1] == SDL_EVENT_MOUSE_BUTTON_DOWN &&
              seen.types[2] == SDL_EVENT_GAMEPAD_BUTTON_DOWN && seen.types[3] == SDL_EVENT_WINDOW_RESIZED &&
              seen.types[4] == SDL_EVENT_QUIT,
          "in the order they were raised");
    check(input.quit, "the poll still acts on the event the hook saw");
    Sys_SetEventHook(NULL, NULL);
    push(SDL_EVENT_KEY_UP);
    check(Sys_PollInput(&input) && seen.count == 5, "a removed hook sees nothing more");
    Sys_SetEventHook(hook, &seen);
    sys_headless = true;
    push(SDL_EVENT_KEY_UP);
    check(Sys_PollInput(&input) && seen.count == 5, "a headless poll pumps nothing and calls no hook");
    sys_headless = false;
    Sys_SetEventHook(NULL, NULL);
    SDL_Quit();
}

static void test_auto_window_size(void) {
    uint32_t w = 0, h = 0;
    check(Sys_AutoWindowSize(3840, 2160, &w, &h) && w == 2160 && h == 1620, "a 4K desktop takes 2160x1620");
    check(Sys_AutoWindowSize(1920, 1080, &w, &h) && w == 1080 && h == 810, "a 1080p desktop takes 1080x810");
    check(Sys_AutoWindowSize(1024, 768, &w, &h) && w == 768 && h == 576, "a 4:3 desktop takes three quarters of it");
    check(Sys_AutoWindowSize(1080, 1920, &w, &h) && w == 808 && h == 606, "a tall desktop is bound by its width");
    check(Sys_AutoWindowSize(UINT32_MAX, 1080, &w, &h) && w == 1080 && h == 810, "a very wide desktop does not overflow");
    check(!Sys_AutoWindowSize(0, 1080, &w, &h) && !Sys_AutoWindowSize(1920, 0, &w, &h) &&
              !Sys_AutoWindowSize(3, 3, &w, &h),
          "an unknown or too small desktop is refused");
}

static void test_cursor_policy(void) {
    check(!Sys_SystemCursorShown(true, true, true), "fullscreen play with a pad hides the cursor");
    check(Sys_SystemCursorShown(true, true, false), "fullscreen with the mouse in use shows it");
    check(Sys_SystemCursorShown(true, false, true), "a plain window shows it whatever was used");
    check(!Sys_SystemCursorShown(false, false, false) && !Sys_SystemCursorShown(false, true, false),
          "a captured or missing mouse never shows it");
    check(!Sys_PadAxisUsed(0) && !Sys_PadAxisUsed(SYS_PAD_USE_AXIS) && !Sys_PadAxisUsed(-SYS_PAD_USE_AXIS),
          "a resting stick that drifts is not use");
    check(Sys_PadAxisUsed(SYS_PAD_USE_AXIS + 1) && Sys_PadAxisUsed(-32768), "a pushed stick is use");
}

static void test_scaled_target(void) {
    uint32_t w = 0, h = 0;
    check(Sys_ScaledTargetSize(320, 240, 1.0, &w, &h) && w == 320 && h == 240, "a tiny window renders at its size");
    check(Sys_ScaledTargetSize(1, 1, 0.01, &w, &h) && w == 1 && h == 1, "a tiny scale never gives an empty target");
    check(Sys_ScaledTargetSize(641, 479, 0.5, &w, &h) && w == 321 && h == 240, "odd sizes round to whole pixels");
    check(Sys_ScaledTargetSize(1920, 1080, 2.0, &w, &h) && w == 3840 && h == 2160, "a larger scale grows the target");
    check(!Sys_ScaledTargetSize(0, 480, 1.0, &w, &h) && !Sys_ScaledTargetSize(640, 480, 0.0, &w, &h) &&
              !Sys_ScaledTargetSize(640, 480, -1.0, &w, &h) && !Sys_ScaledTargetSize(UINT32_MAX, 480, 4.0, &w, &h),
          "an empty window, no scale or an overflow is refused");
}

/** An offscreen start plays on SDL's silent device, and on the driver the environment names when it names one. */
static void test_offscreen_audio(void) {
    const Sys_Config config = {
        .application_id = "test-sys-hooks", .window_title = "hooks", .width = 64, .height = 48, .offscreen = true};
    static const char *const wanted[] = {"disk", "dummy"};
    for (size_t i = 0; i < SDL_arraysize(wanted); ++i) {
        SDL_Environment *environment = SDL_GetEnvironment();
        check(i == 0 ? SDL_SetEnvironmentVariable(environment, "SDL_AUDIODRIVER", wanted[i], true)
                     : SDL_UnsetEnvironmentVariable(environment, "SDL_AUDIODRIVER"),
              "the environment is set");
        check(Sys_Init(&config), "an offscreen start");
        const char *driver = SDL_GetCurrentAudioDriver();
        check(driver && !strcmp(driver, wanted[i]), "an offscreen start has its audio driver");
        Sys_Shutdown();
    }
}

int main(void) {
    test_offscreen_audio();
    test_auto_window_size();
    test_cursor_policy();
    test_scaled_target();
    test_brightness();
    test_filters();
    test_window_modes();
    test_event_hook();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("sys hooks: all checks passed");
    return failures ? 1 : 0;
}
