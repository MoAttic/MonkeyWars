/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Sys video settings and the event hook, with no window and no device: the brightness range and
 * its getter, the texture filter a pass is sampled with, the render target scale filter, the three
 * window modes as SDL is told them, and Sys_SetEventHook seeing every event Sys_PollInput pumps, in
 * order, until it is removed. An offscreen start picks its video and audio drivers too. The poll
 * also gives the menu cursor its pointer and picks between it and the system cursor. SDL's start,
 * event queue and mouse, the render target size, and the video, input and path layers under
 * Sys_Init, are fakes linked over the real calls with --wrap. */
#include "sys/sys_engine.h"
#include "sys/sys_local.h"
#include "sys/sys_video_policy.h"
#include "ui/tests/fake_cursors.h"
#include "ui/ui_cursor.h"
#include "ui/ui_screen.h"
#include "../../../tests/source_tree.h"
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

/* Defines fake_<symbol> under the name the linker gives the wrapped symbol, so no C identifier here
 * is reserved. */
#define FAKE(type, symbol, ...)                                                                    \
    type fake_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                    \
    type fake_##symbol(__VA_ARGS__)

/* What the fake SDL_Init was asked for, and the drivers that were chosen by then. */
static SDL_InitFlags init_flags;
static char init_video[16], init_audio[16];
/* The fake event queue. */
static Uint32 queued[16];
static int queued_count, queued_next;
/* The fake window, mouse, render target and menu layer. */
static struct {
    bool has_mouse, keyboard_focus, mouse_focus, menu_open;
    SDL_WindowFlags flags;
    float x, y;
    int window_w, window_h;
    uint32_t target_w, target_h;
    MoTechCvarRegistry *cvars;
} desk;
/* The fake system cursor: whether it is on, and how often it was hidden and redrawn. Its picture is
 * the fake of fake_cursors.h. */
static bool system_cursor = true;
static int hides;
/* How often the menus were told to drop their pointer. */
static int pointer_rests;

FAKE(bool, SDL_Init, SDL_InitFlags flags) {
    const char *video = SDL_GetHint(SDL_HINT_VIDEO_DRIVER);
    const char *audio = SDL_GetHint(SDL_HINT_AUDIO_DRIVER);
    init_flags = flags;
    const int video_length = snprintf(init_video, sizeof init_video, "%s", video ? video : "");
    const int audio_length = snprintf(init_audio, sizeof init_audio, "%s", audio ? audio : "");
    check(video_length >= 0 && video_length < (int)sizeof init_video, "the video driver name fits");
    check(audio_length >= 0 && audio_length < (int)sizeof init_audio, "the audio driver name fits");
    return true;
}
FAKE(void, SDL_Quit, void) {}
FAKE(bool, SDL_PollEvent, SDL_Event *event) {
    if (queued_next == queued_count)
        return false;
    memset(event, 0, sizeof *event);
    event->type = queued[queued_next++];
    return true;
}
FAKE(SDL_Window *, SDL_GetKeyboardFocus, void) {
    return desk.keyboard_focus ? sys_window : NULL;
}
FAKE(SDL_Window *, SDL_GetMouseFocus, void) {
    return desk.mouse_focus ? sys_window : NULL;
}
FAKE(SDL_MouseButtonFlags, SDL_GetMouseState, float *x, float *y) {
    if (x)
        *x = desk.x;
    if (y)
        *y = desk.y;
    return 0;
}
FAKE(SDL_WindowFlags, SDL_GetWindowFlags, SDL_Window *window) {
    (void)window;
    return desk.flags;
}
FAKE(bool, SDL_GetWindowSize, SDL_Window *window, int *w, int *h) {
    (void)window;
    *w = desk.window_w;
    *h = desk.window_h;
    return true;
}
FAKE(bool, Sys_RenderTargetSize, uint32_t *width, uint32_t *height) {
    *width = desk.target_w;
    *height = desk.target_h;
    return true;
}
/* An engine that only stands for being up: its one use here is the fake below. */
FAKE(MoTechEngine *, Sys_Engine, void) {
    return desk.cvars ? (MoTechEngine *)(uintptr_t)16 : NULL;
}
FAKE(MoTechCvarRegistry *, motech_engine_cvars, MoTechEngine *engine) {
    (void)engine;
    return desk.cvars;
}
FAKE(int, UI_ScreenTop, int layer) {
    return layer == UI_LAYER_MENU && desk.menu_open ? 0 : -1;
}
FAKE(void, UI_ScenePointerRest, void) {
    ++pointer_rests;
}
FAKE(bool, SDL_HasMouse, void) {
    return desk.has_mouse;
}
FAKE(bool, SDL_ShowCursor, void) {
    system_cursor = true;
    return true;
}
FAKE(bool, SDL_HideCursor, void) {
    system_cursor = false;
    ++hides;
    return true;
}
FAKE(bool, SDL_SetWindowRelativeMouseMode, SDL_Window *window, bool enabled) {
    (void)window;
    (void)enabled;
    return true;
}
FAKE(bool, Sys_PathsInit, const char *application_id) {
    return application_id != NULL;
}
FAKE(void, Sys_PathsShutdown, void) {}
FAKE(const char *, Sys_UserPath, Sys_PathKind kind) {
    (void)kind;
    return "fake";
}
FAKE(bool, Sys_VideoInit, const char *title, int width, int height, Sys_WindowMode mode) {
    (void)title;
    (void)width;
    (void)height;
    (void)mode;
    return true;
}
FAKE(void, Sys_VideoShutdown, void) {}
FAKE(void, Sys_InputShutdown, void) {}
/* The shutdown the fake above stands in for. */
void real_Sys_InputShutdown(void) __asm__("__real_Sys_InputShutdown");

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
    check(Sys_SetBrightness(0.0f) && Sys_GetBrightness() == 0.0f,
          "zero brightness is black and taken");
    check(Sys_SetBrightness(4.0f) && Sys_GetBrightness() == 4.0f, "the top of the range is taken");
    check(Sys_SetBrightness(1.5f) && Sys_GetBrightness() == 1.5f, "1.5 taken");
    check(!Sys_SetBrightness(4.01f) && Sys_GetBrightness() == 1.5f,
          "above the range is refused and keeps the value");
    check(!Sys_SetBrightness(-0.01f) && Sys_GetBrightness() == 1.5f,
          "below zero is refused and keeps the value");
    check(!Sys_SetBrightness(NAN) && !Sys_SetBrightness(INFINITY) && Sys_GetBrightness() == 1.5f,
          "not finite is refused and keeps the value");
    check(Sys_SetBrightness(1.0f) && Sys_GetBrightness() == 1.0f, "back to neutral");
}

static void test_filters(void) {
    check(Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_HARDWARE, "the filter starts on hardware");
    check(Sys_SetTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT) &&
              Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_THREE_POINT,
          "three point taken");
    check(!Sys_SetTextureFilter(filter_of(3)) && !Sys_SetTextureFilter(filter_of(-1)) &&
              Sys_GetTextureFilter() == SYS_TEXTURE_FILTER_THREE_POINT,
          "a value that is no filter is refused and keeps the setting");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT, R_TEXFILTER_HARDWARE) ==
              R_TEXFILTER_THREE_POINT,
          "a pass on hardware takes the chosen filter");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_THREE_POINT, R_TEXFILTER_POINT) ==
              R_TEXFILTER_POINT,
          "a pass that names point keeps it");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_POINT, R_TEXFILTER_THREE_POINT) ==
              R_TEXFILTER_THREE_POINT,
          "a pass that names three point keeps it");
    check(Sys_EffectiveTextureFilter(SYS_TEXTURE_FILTER_HARDWARE, R_TEXFILTER_HARDWARE) ==
              R_TEXFILTER_HARDWARE,
          "hardware on both stays hardware");
    check(Sys_SetTextureFilter(SYS_TEXTURE_FILTER_HARDWARE), "back to hardware");

    float three = -1.0f;
    check(Sys_SampleFilter(R_FILTER_LINEAR, R_TEXFILTER_THREE_POINT, &three) == R_FILTER_NEAREST && three == 1.0f,
          "a linear texture under three point is point sampled and blended in the shader");
    check(Sys_SampleFilter(R_FILTER_PICTURE, R_TEXFILTER_THREE_POINT, &three) == R_FILTER_LINEAR && three == 0.0f,
          "a whole picture stays bilinear under three point");
    check(Sys_SampleFilter(R_FILTER_PICTURE, R_TEXFILTER_HARDWARE, &three) == R_FILTER_LINEAR && three == 0.0f,
          "a whole picture is bilinear on hardware");
    check(Sys_SampleFilter(R_FILTER_PICTURE, R_TEXFILTER_POINT, &three) == R_FILTER_NEAREST && three == 0.0f &&
              Sys_SampleFilter(R_FILTER_LINEAR, R_TEXFILTER_POINT, &three) == R_FILTER_NEAREST,
          "point applies to pictures and textures alike");
    check(Sys_SampleFilter(R_FILTER_NEAREST, R_TEXFILTER_THREE_POINT, &three) == R_FILTER_NEAREST && three == 0.0f,
          "a nearest texture stays nearest");

    check(Sys_GetWorldSmooth(), "the world starts smooth");
    check(Sys_ScaleLinear(false, true), "a scaled target is linear when smooth");
    check(!Sys_ScaleLinear(false, false), "a scaled target keeps hard pixels when not smooth");
    check(!Sys_ScaleLinear(true, true) && !Sys_ScaleLinear(true, false),
          "an equal size is copied as it is");
    check(Sys_DrawFilter(false, R_FILTER_NEAREST, true) == R_FILTER_NEAREST, "a plain draw keeps its filter");
    check(Sys_DrawFilter(true, R_FILTER_NEAREST, true) == R_FILTER_LINEAR, "a smooth composite is linear");
    check(Sys_DrawFilter(true, R_FILTER_LINEAR, false) == R_FILTER_NEAREST, "a hard composite is nearest");
    check(Sys_DrawHard(true, 0.0f, false) == 1.0f && Sys_DrawHard(true, 0.0f, true) == 0.0f,
          "a smoothed composite keeps its squares while the world is hard");
    check(Sys_DrawHard(false, 1.0f, true) == 1.0f && Sys_DrawHard(false, 0.0f, false) == 0.0f,
          "any other draw keeps its three point mark");
    Sys_SetWorldSmooth(false);
    check(!Sys_GetWorldSmooth(), "world smooth off is read back");
    Sys_SetWorldSmooth(true);
    check(Sys_GetWorldSmooth(), "world smooth on is read back");
}

static void test_window_modes(void) {
    Sys_WindowPlan plan;
    check(Sys_WindowPlanFor(SYS_WINDOW_WINDOWED, &plan) && !plan.fullscreen && !plan.exclusive,
          "windowed leaves fullscreen");
    check(Sys_WindowPlanFor(SYS_WINDOW_BORDERLESS, &plan) && plan.fullscreen && !plan.exclusive,
          "borderless is the desktop fullscreen with no display mode of its own");
    check(Sys_WindowPlanFor(SYS_WINDOW_FULLSCREEN, &plan) && plan.fullscreen && plan.exclusive,
          "fullscreen holds a display mode");
    check(!Sys_WindowPlanFor(window_mode_of(3), &plan) &&
              !Sys_WindowPlanFor(window_mode_of(-1), &plan),
          "a value that is no mode has no plan");
    check(Sys_WindowModeOf(false, false) == SYS_WINDOW_WINDOWED &&
              Sys_WindowModeOf(false, true) == SYS_WINDOW_WINDOWED,
          "not fullscreen reads as windowed");
    check(Sys_WindowModeOf(true, false) == SYS_WINDOW_BORDERLESS,
          "fullscreen with no mode reads as borderless");
    check(Sys_WindowModeOf(true, true) == SYS_WINDOW_FULLSCREEN,
          "fullscreen with a mode reads as fullscreen");
    /* The three modes keep the order of the options screen (WIN_WINDOWED, UI_WIN_BORDERLESS,
     * WIN_FULLSCREEN). */
    check(SYS_WINDOW_WINDOWED == 0 && SYS_WINDOW_BORDERLESS == 1 && SYS_WINDOW_FULLSCREEN == 2,
          "mode values");
    Sys_DisplayRequest request = {.mode = SYS_WINDOW_BORDERLESS};
    char error[128];
    check(!Sys_ApplyDisplay(&request, error, sizeof error) && error[0],
          "no window refuses a display change with its text");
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
    queued[queued_count++] = type;
}

static void test_event_hook(void) {
    sys_window = (SDL_Window *)(uintptr_t)8; /* never touched: every call that takes it is a fake */
    Sys_Input input;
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
              seen.types[2] == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
              seen.types[3] == SDL_EVENT_WINDOW_RESIZED && seen.types[4] == SDL_EVENT_QUIT,
          "in the order they were raised");
    check(input.quit, "the poll still acts on the event the hook saw");
    Sys_SetEventHook(NULL, NULL);
    push(SDL_EVENT_KEY_UP);
    check(Sys_PollInput(&input) && seen.count == 5, "a removed hook sees nothing more");
    Sys_SetEventHook(hook, &seen);
    sys_headless = true;
    push(SDL_EVENT_KEY_UP);
    check(Sys_PollInput(&input) && seen.count == 5,
          "a headless poll pumps nothing and calls no hook");
    sys_headless = false;
    Sys_SetEventHook(NULL, NULL);
    sys_window = NULL;
}

/** One poll over the queued events. */
static void poll_once(void) {
    Sys_Input input;
    check(Sys_PollInput(&input), "poll answers");
}

/** The pointer the menu cursor holds is at the given target pixel. */
static bool pointer_at(float x, float y) {
    float px = -1.0f, py = -1.0f;
    return UI_CursorPointerGet(&px, &py) && fabsf(px - x) < 0.01f && fabsf(py - y) < 0.01f;
}

static bool pointer_absent(void) {
    float x, y;
    return !UI_CursorPointerGet(&x, &y);
}

/** The cursor picture the frame would show: 0 for the system one, else its side. */
static int shown_side(void) {
    check(UI_CursorApply(240.0f, false) == MOTECH_OK, "the cursor applies");
    return fake_cursor_shown() ? fake_cursor_shown()->side : 0;
}

/* Over a menu the system cursor stays on and takes our picture, sized to the picture on screen. */
static void test_menu_cursor(void) {
    MoTechVfs *vfs = motech_vfs_create();
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    check(vfs && cvars && motech_cvar_register(cvars, UI_CURSOR_CVAR, "0", 0), "the cursor fixtures");
    if (!vfs || !cvars)
        return;
    motech_vfs_set_fs(vfs, motech_fs_host());
    check(motech_vfs_add_layer(vfs, "base", Test_SourcePath("code/assets/ui")) == MOTECH_OK && UI_CursorLoad(vfs) == MOTECH_OK,
          "the shipped cursor loads");
    sys_window = (SDL_Window *)(uintptr_t)8; /* never touched: every call that takes it is a fake */
    /* A 1000x720 window over a 1920x1440 target: bars of 20 window pixels left and right, then twice the size. */
    desk.has_mouse = desk.keyboard_focus = desk.mouse_focus = desk.menu_open = true;
    desk.flags = SDL_WINDOW_INPUT_FOCUS;
    desk.x = 120.0f;
    desk.y = 200.0f;
    desk.window_w = 1000;
    desk.window_h = 720;
    desk.target_w = 1920;
    desk.target_h = 1440;
    desk.cvars = cvars;

    push(SDL_EVENT_MOUSE_BUTTON_DOWN); /* the mouse is the device in use */
    poll_once();
    check(system_cursor && shown_side() == 48, "over a menu the cursor shows at the scale of the picture");
    check(pointer_at(200.0f, 400.0f), "the pointer is at the mapped pixel");

    const int redrawn = fake_cursors.redraws;
    poll_once();
    check(fake_cursors.redraws == redrawn, "an unchanged state is not applied again");
    push(SDL_EVENT_WINDOW_MOUSE_ENTER);
    poll_once();
    check(fake_cursors.redraws == redrawn + 1, "an enter event applies the state again");
    push(SDL_EVENT_WINDOW_FOCUS_GAINED);
    poll_once();
    check(fake_cursors.redraws == redrawn + 2, "gaining the focus applies the state again");

    /* A tall window holds a 4:3 picture 540 units high between its bars. */
    desk.window_w = 720;
    desk.window_h = 1000;
    desk.y = 500.0f;
    poll_once();
    check(shown_side() == 32, "the cursor is sized by the picture, not the window");
    desk.window_w = 1000;
    desk.window_h = 720;
    desk.y = 200.0f;
    poll_once();

    check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "2") == MOTECH_OK, "ui_cursorStyle off");
    poll_once();
    check(system_cursor && shown_side() == 0, "with ui_cursorStyle off the system cursor shows");
    check(motech_cvar_set(cvars, UI_CURSOR_CVAR, "0") == MOTECH_OK, "ui_cursorStyle on");

    desk.x = 5.0f;
    poll_once();
    check(pointer_absent() && system_cursor && shown_side() == 0, "a point in the letterbox bars is no pointer");
    desk.x = 120.0f;
    desk.mouse_focus = false;
    poll_once();
    check(pointer_absent(), "a mouse outside the window is no pointer");
    desk.mouse_focus = true;

    UI_CursorUnload();
    check(UI_CursorLoad(vfs) == MOTECH_OK, "the cursor loads again");
    poll_once();
    check(system_cursor && shown_side() == 48, "the poll binds the cvars again after an unload");

    check(system_cursor, "the cursor shows over the menu of a plain window");
    const int rested = pointer_rests;
    push(SDL_EVENT_GAMEPAD_BUTTON_DOWN);
    poll_once();
    check(!system_cursor && pointer_absent() && shown_side() == 0, "a pad button hides the cursor in the same poll");
    check(pointer_rests == rested + 1, "and the menus drop their pointer");
    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    poll_once();
    check(system_cursor && shown_side() == 48 && pointer_rests == rested + 1, "the mouse brings the cursor back");

    desk.flags = SDL_WINDOW_INPUT_FOCUS | SDL_WINDOW_FULLSCREEN;
    push(SDL_EVENT_GAMEPAD_BUTTON_DOWN);
    poll_once();
    check(!system_cursor && pointer_absent() && shown_side() == 0, "after the pad in fullscreen no cursor shows");

    desk.flags = SDL_WINDOW_INPUT_FOCUS;
    desk.menu_open = false;
    push(SDL_EVENT_MOUSE_BUTTON_DOWN);
    poll_once();
    check(!system_cursor && pointer_absent() && shown_side() == 0 && hides > 0, "a captured mouse in a match shows none");

    desk.menu_open = true;
    poll_once();
    check(pointer_at(200.0f, 400.0f), "the menu brings the pointer back");
    real_Sys_InputShutdown();
    check(pointer_absent(), "shutdown forgets the pointer");

    UI_CursorUnload();
    motech_cvar_registry_destroy(cvars);
    motech_vfs_destroy(vfs);
    memset(&desk, 0, sizeof desk);
    sys_window = NULL;
}

/* The launch of a fullscreen game with a mouse and no pad used: boot and a demo come up without the keyboard focus,
 * then play takes it. */
static void test_launch_cursor(void) {
    sys_window = (SDL_Window *)(uintptr_t)8; /* never touched: every call that takes it is a fake */
    real_Sys_InputShutdown();
    desk.has_mouse = true;
    desk.flags = SDL_WINDOW_FULLSCREEN;
    system_cursor = true;
    push(SDL_EVENT_MOUSE_BUTTON_DOWN); /* no pad in use, whatever an earlier test left */
    poll_once();
    check(!system_cursor, "boot shows no cursor");

    desk.mouse_focus = true;
    push(SDL_EVENT_WINDOW_MOUSE_ENTER);
    poll_once();
    check(!system_cursor, "a demo launch shows no cursor with the pointer over it");

    desk.keyboard_focus = true;
    desk.flags = SDL_WINDOW_FULLSCREEN | SDL_WINDOW_INPUT_FOCUS;
    poll_once();
    check(!system_cursor, "gameplay shows no cursor");

    desk.menu_open = true;
    poll_once();
    check(system_cursor, "a menu shows the cursor");

    desk.menu_open = false;
    desk.keyboard_focus = false;
    desk.flags = SDL_WINDOW_FULLSCREEN;
    poll_once();
    check(!system_cursor, "gameplay that lost the focus shows no cursor");

    real_Sys_InputShutdown();
    memset(&desk, 0, sizeof desk);
    sys_window = NULL;
}

static void test_auto_window_size(void) {
    uint32_t w = 0, h = 0;
    check(Sys_AutoWindowSize(3840, 2160, &w, &h) && w == 2160 && h == 1620,
          "a 4K desktop takes 2160x1620");
    check(Sys_AutoWindowSize(1920, 1080, &w, &h) && w == 1080 && h == 810,
          "a 1080p desktop takes 1080x810");
    check(Sys_AutoWindowSize(1024, 768, &w, &h) && w == 768 && h == 576,
          "a 4:3 desktop takes three quarters of it");
    check(Sys_AutoWindowSize(1080, 1920, &w, &h) && w == 808 && h == 606,
          "a tall desktop is bound by its width");
    check(Sys_AutoWindowSize(UINT32_MAX, 1080, &w, &h) && w == 1080 && h == 810,
          "a very wide desktop does not overflow");
    check(!Sys_AutoWindowSize(0, 1080, &w, &h) && !Sys_AutoWindowSize(1920, 0, &w, &h) &&
              !Sys_AutoWindowSize(3, 3, &w, &h),
          "an unknown or too small desktop is refused");
}

static void test_cursor_policy(void) {
    check(!Sys_SystemCursorShown(true, true, true, true), "a fullscreen menu driven with a pad hides the cursor");
    check(Sys_SystemCursorShown(true, true, true, false), "a fullscreen menu with the mouse in use shows it");
    check(!Sys_SystemCursorShown(true, true, false, false), "fullscreen with no menu up hides it");
    check(!Sys_SystemCursorShown(true, false, true, true), "a plain window driven with a pad hides it too");
    check(Sys_SystemCursorShown(true, false, false, false), "a plain window with the mouse in use shows it");
    check(!Sys_SystemCursorShown(false, false, true, false) && !Sys_SystemCursorShown(false, true, true, false),
          "a captured or missing mouse never shows it");
    check(!Sys_PadAxisUsed(0) && !Sys_PadAxisUsed(SYS_PAD_USE_AXIS) &&
              !Sys_PadAxisUsed(-SYS_PAD_USE_AXIS),
          "a resting stick that drifts is not use");
    check(Sys_PadAxisUsed(SYS_PAD_USE_AXIS + 1) && Sys_PadAxisUsed(-32768),
          "a pushed stick is use");
}

/* Starts offscreen with no driver hint held and the environment naming audio, or no audio driver
 * when NULL. */
static void start_offscreen(const char *audio) {
    const Sys_Config config = {.application_id = "test-sys-hooks",
                               .window_title = "hooks",
                               .width = 64,
                               .height = 48,
                               .offscreen = true};
    SDL_Environment *environment = SDL_GetEnvironment();
    check(SDL_UnsetEnvironmentVariable(environment, "SDL_VIDEODRIVER") &&
              (audio ? SDL_SetEnvironmentVariable(environment, "SDL_AUDIODRIVER", audio, true)
                     : SDL_UnsetEnvironmentVariable(environment, "SDL_AUDIODRIVER")),
          "the environment is set");
    (void)SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
    (void)SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
    check(Sys_Init(&config), "an offscreen start");
    Sys_Shutdown();
}

/** An offscreen start opens the offscreen video driver and asks for video, audio and gamepads. */
static void test_offscreen_video(void) {
    start_offscreen(NULL);
    check(init_flags == (SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD),
          "an offscreen start asks for its devices");
    check(!strcmp(init_video, "offscreen"), "an offscreen start takes the offscreen video driver");
}

/** An offscreen start plays on SDL's silent device, and on the driver the environment names when it
 * names one. */
static void test_offscreen_audio(void) {
    start_offscreen("disk");
    check(!strcmp(init_audio, "disk"), "the driver the environment names is kept");
    start_offscreen(NULL);
    check(!strcmp(init_audio, "dummy"), "with none named the silent driver is taken");
}

int main(void) {
    test_offscreen_video();
    test_offscreen_audio();
    test_auto_window_size();
    test_cursor_policy();
    test_brightness();
    test_filters();
    test_window_modes();
    test_event_hook();
    test_menu_cursor();
    test_launch_cursor();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("sys hooks: all checks passed");
    return failures ? 1 : 0;
}
