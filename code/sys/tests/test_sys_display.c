/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The window modes of sys_video.c over a faked display: the automatic window takes its size from
 * the usable desktop, fullscreen takes the display's desktop mode while a small window size is
 * asked for, a display that lists no mode refuses fullscreen, and a borderless start is fullscreen
 * before the startup task runs. SDL's window and display calls, the GPU device and the path and
 * input layers are fakes linked over the real calls with --wrap. */
#include "sys/sys_gpu.h"
#include "sys/sys_local.h"
#include "sys/sys_video_policy.h"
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

enum { DESKTOP_W = 1920, DESKTOP_H = 1080, USABLE_H = 1050, DISPLAY = 1 };

/* The one fake window on the one fake display. */
static struct {
    int w, h; /* the size asked for, which a fullscreen window does not have */
    bool fullscreen, exclusive;
    int leaves; /* how often it left fullscreen */
} window;
static SDL_DisplayMode desktop_mode = {
    .displayID = DISPLAY, .w = DESKTOP_W, .h = DESKTOP_H, .refresh_rate = 60.0f};
/* How many fullscreen modes the display lists. */
static int listed_modes;

static SDL_Window *fake_window(void) {
    return (SDL_Window *)&window;
}

FAKE(bool, SDL_Init, SDL_InitFlags flags) {
    return flags != 0;
}
FAKE(void, SDL_Quit, void) {}
FAKE(const char *, SDL_GetCurrentVideoDriver, void) {
    return "dummy";
}
FAKE(SDL_DisplayID, SDL_GetPrimaryDisplay, void) {
    return DISPLAY;
}
FAKE(SDL_DisplayID, SDL_GetDisplayForWindow, SDL_Window *handle) {
    return handle ? DISPLAY : 0;
}
FAKE(SDL_DisplayID *, SDL_GetDisplays, int *count) {
    SDL_DisplayID *displays = SDL_calloc(2, sizeof *displays);
    if (displays)
        displays[0] = DISPLAY;
    *count = displays ? 1 : 0;
    return displays;
}
FAKE(bool, SDL_GetDisplayUsableBounds, SDL_DisplayID display, SDL_Rect *rect) {
    *rect = (SDL_Rect){0, 0, DESKTOP_W, USABLE_H};
    return display == DISPLAY;
}
FAKE(const SDL_DisplayMode *, SDL_GetDesktopDisplayMode, SDL_DisplayID display) {
    return display == DISPLAY ? &desktop_mode : NULL;
}
FAKE(const SDL_DisplayMode *, SDL_GetCurrentDisplayMode, SDL_DisplayID display) {
    return display == DISPLAY ? &desktop_mode : NULL;
}
/* NOLINTNEXTLINE(bugprone-easily-swappable-parameters): the fake takes SDL's own signature. */
/* The desktop mode, a second rate of it and a smaller size with no known rate. */
FAKE(SDL_DisplayMode **, SDL_GetFullscreenDisplayModes, SDL_DisplayID display, int *count) {
    static const SDL_DisplayMode modes[] = {
        {.w = DESKTOP_W, .h = DESKTOP_H, .refresh_rate = 143.981f},
        {.w = DESKTOP_W, .h = DESKTOP_H, .refresh_rate = 60.0f},
        {.w = 1280, .h = 720},
    };
    *count = display == DISPLAY ? listed_modes : 0;
    SDL_DisplayMode **listed = (SDL_DisplayMode **)SDL_calloc(4, sizeof *listed);
    for (int i = 0; listed && i < *count && i < 3; ++i)
        listed[i] = (SDL_DisplayMode *)&modes[i];
    return listed;
}
/* NOLINTBEGIN(bugprone-easily-swappable-parameters): the seam takes the signature of SDL. */
FAKE(bool, SDL_GetClosestFullscreenDisplayMode, SDL_DisplayID display, int w, int h,
     float refresh_rate, bool include_high_density_modes, SDL_DisplayMode *closest) {
    (void)w;
    (void)h;
    (void)refresh_rate;
    (void)include_high_density_modes;
    *closest = desktop_mode;
    return display == DISPLAY && listed_modes > 0;
}
/* NOLINTEND(bugprone-easily-swappable-parameters) */
FAKE(SDL_Window *, SDL_CreateWindow, const char *title, int w, int h, SDL_WindowFlags flags) {
    (void)title;
    window.w = w;
    window.h = h;
    window.fullscreen = (flags & SDL_WINDOW_FULLSCREEN) != 0;
    window.exclusive = false;
    return fake_window();
}
FAKE(void, SDL_DestroyWindow, SDL_Window *handle) {
    (void)handle;
}
FAKE(bool, SDL_SyncWindow, SDL_Window *handle) {
    return handle != NULL;
}
FAKE(bool, SDL_SetWindowSize, SDL_Window *handle, int w, int h) {
    window.w = w;
    window.h = h;
    return handle != NULL;
}
FAKE(bool, SDL_GetWindowSize, SDL_Window *handle, int *w, int *h) {
    *w = window.fullscreen ? DESKTOP_W : window.w;
    *h = window.fullscreen ? DESKTOP_H : window.h;
    return handle != NULL;
}
FAKE(bool, SDL_GetWindowSizeInPixels, SDL_Window *handle, int *w, int *h) {
    return fake_SDL_GetWindowSize(handle, w, h);
}
FAKE(bool, SDL_SetWindowFullscreen, SDL_Window *handle, bool fullscreen) {
    if (window.fullscreen && !fullscreen)
        ++window.leaves;
    window.fullscreen = fullscreen;
    return handle != NULL;
}
FAKE(bool, SDL_SetWindowFullscreenMode, SDL_Window *handle, const SDL_DisplayMode *mode) {
    window.exclusive = mode != NULL;
    return handle != NULL;
}
FAKE(const SDL_DisplayMode *, SDL_GetWindowFullscreenMode, SDL_Window *handle) {
    return handle && window.exclusive ? &desktop_mode : NULL;
}
FAKE(SDL_WindowFlags, SDL_GetWindowFlags, SDL_Window *handle) {
    return handle && window.fullscreen ? SDL_WINDOW_FULLSCREEN : 0;
}
FAKE(bool, SDL_AddEventWatch, SDL_EventFilter filter, void *userdata) {
    (void)userdata;
    return filter != NULL;
}
FAKE(void, SDL_RemoveEventWatch, SDL_EventFilter filter, void *userdata) {
    (void)filter;
    (void)userdata;
}

/* The device opens on any window and makes nothing. */
static bool device_open(struct SDL_Window *handle, bool headless, char *error, size_t size) {
    (void)error;
    (void)size;
    return handle && headless;
}
static void device_close(void) {}
static bool device_select(const char *renderer, const char *adapter, char *error, size_t size) {
    (void)error;
    (void)size;
    return renderer && adapter;
}
static bool device_info(Sys_GpuInfo *out) {
    *out = (Sys_GpuInfo){0};
    return true;
}
static const char *device_needs(void) {
    return "a device";
}
static const Sys_GpuDevice device = {
    .needs = device_needs,
    .open = device_open, .close = device_close, .select = device_select, .info = device_info};
FAKE(const Sys_GpuDevice *, Sys_GpuBackend, void) {
    return &device;
}
FAKE(uint64_t, Sys_GpuWindowFlags, void) {
    return 0;
}

FAKE(bool, Sys_PathsInit, const char *application_id) {
    return application_id != NULL;
}
FAKE(void, Sys_PathsShutdown, void) {}
FAKE(const char *, Sys_UserPath, Sys_PathKind kind) {
    (void)kind;
    return "fake";
}
FAKE(void, Sys_InputShutdown, void) {}

/* Starts on a fresh window of the automatic size. */
static bool start(Sys_WindowMode mode, int modes) {
    const Sys_Config config = {
        .application_id = "test-sys-display", .window_title = "display", .mode = mode};
    memset(&window, 0, sizeof window);
    listed_modes = modes;
    const bool ok = Sys_Init(&config);
    check(ok, "a start opens a window");
    return ok;
}

/* The size Sys_AutoWindowSize gives the usable desktop. */
static bool is_automatic(void) {
    uint32_t auto_w = 0, auto_h = 0;
    return Sys_AutoWindowSize(DESKTOP_W, USABLE_H, &auto_w, &auto_h) && window.w == (int)auto_w &&
           window.h == (int)auto_h;
}

static bool apply(Sys_WindowMode mode, uint32_t width, uint32_t height) {
    const Sys_DisplayRequest request = {.mode = mode, .width = width, .height = height};
    char error[256];
    return Sys_ApplyDisplay(&request, error, sizeof error);
}

/* The mode the display report names. */
static Sys_WindowMode reported_mode(void) {
    Sys_DisplayInfo info = {0};
    check(Sys_GetDisplayInfo(&info) && info.desktop_width == DESKTOP_W &&
              info.desktop_height == DESKTOP_H,
          "the display reads back");
    return info.mode;
}

static void a_start_takes_the_automatic_window(void) {
    if (!start(SYS_WINDOW_WINDOWED, 1))
        return;
    check(is_automatic() && !window.fullscreen, "a start with no size takes the automatic window");
    check(reported_mode() == SYS_WINDOW_WINDOWED, "the report names windowed");
    Sys_Shutdown();
}

/* A start with no ROM holds its window out of fullscreen for the file picker, that one start only. */
static void a_held_start_opens_windowed(void) {
    Sys_VideoHoldWindowed();
    if (!start(SYS_WINDOW_FULLSCREEN, 1))
        return;
    check(!window.fullscreen && reported_mode() == SYS_WINDOW_WINDOWED, "a held start opens windowed");
    check(apply(SYS_WINDOW_FULLSCREEN, 640, 480) && window.fullscreen, "the saved display applies after it");
    Sys_Shutdown();
    if (!start(SYS_WINDOW_FULLSCREEN, 1))
        return;
    check(window.fullscreen, "the next start opens as asked");
    Sys_Shutdown();
}

static void fullscreen_fills_the_desktop_mode(void) {
    if (!start(SYS_WINDOW_WINDOWED, 1))
        return;
    check(apply(SYS_WINDOW_FULLSCREEN, 640, 480), "fullscreen applies");
    check(window.fullscreen && window.exclusive, "fullscreen holds the desktop mode");
    check(reported_mode() == SYS_WINDOW_FULLSCREEN, "the report names fullscreen");
    Sys_Shutdown();
}

static void fullscreen_with_no_mode_is_refused_whole(void) {
    if (!start(SYS_WINDOW_WINDOWED, 0))
        return;
    check(!apply(SYS_WINDOW_FULLSCREEN, 640, 480), "fullscreen with no display mode is refused");
    check(is_automatic() && !window.fullscreen, "a refused fullscreen keeps the window");
    Sys_Shutdown();
}

static void borderless_fills_the_desktop_and_windowed_comes_back(void) {
    if (!start(SYS_WINDOW_WINDOWED, 1))
        return;
    uint32_t auto_w = (uint32_t)window.w, auto_h = (uint32_t)window.h;
    check(apply(SYS_WINDOW_BORDERLESS, 0, 0), "borderless applies");
    check(window.fullscreen && !window.exclusive, "borderless is fullscreen with no display mode");
    check(reported_mode() == SYS_WINDOW_BORDERLESS, "the report names borderless");
    check(apply(SYS_WINDOW_WINDOWED, auto_w, auto_h), "windowed applies after borderless");
    check(!window.fullscreen && is_automatic(),
          "windowed after borderless takes the automatic size");
    Sys_Shutdown();
}

/* What the startup task, where the ROM is unpacked, finds the window to be. */
typedef struct {
    bool ran, fullscreen;
    int w, h;
} AtStart;

static Sys_StartupResult note_window(void *context) {
    AtStart *seen = context;
    seen->ran = true;
    seen->fullscreen = window.fullscreen;
    return SDL_GetWindowSize(sys_window, &seen->w, &seen->h) ? SYS_STARTUP_READY : SYS_STARTUP_FAILED;
}

/* A borderless start is fullscreen before the startup task runs, and a repeated request leaves it
 * there. */
static void a_borderless_start_is_fullscreen_from_the_first_frame(void) {
    AtStart seen = {0};
    Sys_VideoSetStartupTask(note_window, &seen);
    if (!start(SYS_WINDOW_BORDERLESS, 1))
        return;
    check(seen.ran && seen.fullscreen, "the startup task runs in a fullscreen window");
    check(seen.w == DESKTOP_W && seen.h == DESKTOP_H, "the startup task sees the desktop size");
    check(apply(SYS_WINDOW_BORDERLESS, 0, 0), "the same mode applies again");
    check(window.leaves == 0, "the same mode does not leave fullscreen");
    Sys_Shutdown();
}

static void the_display_lists_its_modes(void) {
    if (!start(SYS_WINDOW_WINDOWED, 3))
        return;
    MoTechDisplayMode modes[3] = {0};
    size_t count = 0;
    check(Sys_GetDisplayModes(modes, 3, &count) && count == 3, "each mode is listed");
    check(modes[0].width == DESKTOP_W && modes[0].height == DESKTOP_H && modes[0].refresh_mhz == 143981,
          "a rate is in millihertz");
    check(modes[2].width == 1280 && modes[2].height == 720 && modes[2].refresh_mhz == 0, "an unknown rate is 0");
    count = 7;
    check(!Sys_GetDisplayModes(modes, 2, &count) && count == 7, "a list too long writes nothing");
    Sys_Shutdown();
}

int main(void) {
    the_display_lists_its_modes();
    a_start_takes_the_automatic_window();
    fullscreen_fills_the_desktop_mode();
    a_held_start_opens_windowed();
    fullscreen_with_no_mode_is_refused_whole();
    borderless_fills_the_desktop_and_windowed_comes_back();
    a_borderless_start_is_fullscreen_from_the_first_frame();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("sys display: all checks passed");
    return failures ? 1 : 0;
}
