/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The window modes on a real SDL window, on whatever video driver the environment names: the automatic window takes its
 * size from the usable desktop, and fullscreen takes the display's desktop mode while a small window size is asked for.
 * A driver that lists no display mode refuses fullscreen. Each step prints the sizes it measured. */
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

/* Presents some black frames as the game loop does: a Wayland window takes a new state only with a frame. The dummy
 * driver has no device to draw with. */
static void frames(void) {
    const char *driver = SDL_GetCurrentVideoDriver();
    if (!driver || !strcmp(driver, "dummy"))
        return;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    for (int i = 0; i < 8; ++i) {
        R_CommandList commands;
        R_Begin(&commands, black);
        R_Pass clear;
        R_PassInit(&clear);
        clear.clear_flags = R_CLEAR_ALL;
        check(R_SubmitPass(&commands, &clear) && Sys_Render(&commands), "a frame presents");
        R_Free(&commands);
        SDL_PumpEvents();
    }
}

/* The window's size in window coordinates, printed with its pixel size and mode. */
static void measure(const char *step, int *w, int *h) {
    int pixel_w = 0, pixel_h = 0;
    frames();
    Sys_DisplayInfo info = {0};
    check(SDL_SyncWindow(sys_window) && SDL_GetWindowSize(sys_window, w, h) &&
              SDL_GetWindowSizeInPixels(sys_window, &pixel_w, &pixel_h) && Sys_GetDisplayInfo(&info),
          "the window reads back");
    printf("%s: window %dx%d, pixels %dx%d, mode %d, desktop %ux%u\n", step, *w, *h, pixel_w, pixel_h, (int)info.mode,
           info.desktop_width, info.desktop_height);
}

static bool apply(Sys_WindowMode mode, uint32_t width, uint32_t height) {
    const Sys_DisplayRequest request = {.mode = mode, .width = width, .height = height};
    float scale = 0.0f;
    char error[256];
    const bool ok = Sys_ApplyDisplay(&request, &scale, error, sizeof error);
    if (!ok)
        (void)fprintf(stderr, "apply mode %d: %s\n", (int)mode, error);
    return ok;
}

/* What the startup task, where the ROM is unpacked, finds the window to be. */
typedef struct {
    bool ran, fullscreen;
    int w, h;
} AtStart;

static bool note_window(void *context) {
    AtStart *seen = context;
    seen->ran = true;
    seen->fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
    return SDL_GetWindowSize(sys_window, &seen->w, &seen->h);
}

static bool SDLCALL count_leaves(void *context, SDL_Event *event) {
    if (event->type == SDL_EVENT_WINDOW_LEAVE_FULLSCREEN)
        ++*(int *)context;
    return true;
}

/* A borderless start is fullscreen before the startup task runs, and a new render scale leaves it there. */
static void borderless_start(void) {
    const Sys_Config config = {.application_id = "test-sys-display", .window_title = "display",
                               .mode = SYS_WINDOW_BORDERLESS};
    AtStart seen = {0};
    Sys_VideoSetStartupTask(note_window, &seen);
    if (!Sys_Init(&config)) {
        check(false, "a borderless start opens");
        return;
    }
    const SDL_DisplayMode *desktop = SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(sys_window));
    check(seen.ran && seen.fullscreen, "the startup task runs in a fullscreen window");
    check(desktop && seen.w == desktop->w && seen.h == desktop->h, "the startup task sees the desktop size");
    int left = 0;
    check(SDL_AddEventWatch(count_leaves, &left), "the window events are watched");
    const Sys_DisplayRequest scaled = {.mode = SYS_WINDOW_BORDERLESS, .scale = 0.5f};
    float scale = 0.0f;
    char error[256];
    check(Sys_ApplyDisplay(&scaled, &scale, error, sizeof error) && scale == 0.5f, "a new render scale applies");
    SDL_PumpEvents();
    check(left == 0, "a new render scale does not leave fullscreen");
    SDL_RemoveEventWatch(count_leaves, &left);
    Sys_Shutdown();
}

int main(void) {
    const Sys_Config config = {.application_id = "test-sys-display", .window_title = "display"};
    if (!Sys_Init(&config)) {
        (void)fprintf(stderr, "FAIL: no window on this video driver: %s\n", SDL_GetError());
        return 1;
    }
    printf("video driver %s\n", SDL_GetCurrentVideoDriver());
    const SDL_DisplayID display = SDL_GetDisplayForWindow(sys_window);
    const SDL_DisplayMode *desktop = SDL_GetDesktopDisplayMode(display);
    SDL_Rect usable = {0};
    uint32_t auto_w = 0, auto_h = 0;
    check(desktop && SDL_GetDisplayUsableBounds(display, &usable) &&
              Sys_AutoWindowSize((uint32_t)usable.w, (uint32_t)usable.h, &auto_w, &auto_h),
          "the display has a desktop mode and usable bounds");
    int w = 0, h = 0;
    measure("start", &w, &h);
    check(w == (int)auto_w && h == (int)auto_h, "a start with no size takes the automatic window");

    int modes = 0;
    SDL_DisplayMode **listed = SDL_GetFullscreenDisplayModes(display, &modes);
    SDL_free((void *)listed);
    printf("display modes listed: %d\n", modes);
    if (modes) {
        check(apply(SYS_WINDOW_FULLSCREEN, 640, 480), "fullscreen applies");
        measure("fullscreen asked with 640x480", &w, &h);
        check(desktop && w == desktop->w && h == desktop->h, "fullscreen fills the desktop mode");
    } else {
        /* The dummy driver lists none, so there is no mode to take: the change is refused whole. */
        check(!apply(SYS_WINDOW_FULLSCREEN, 640, 480), "fullscreen with no display mode is refused");
        measure("fullscreen refused", &w, &h);
        check(w == (int)auto_w && h == (int)auto_h, "a refused fullscreen keeps the window");
    }

    check(apply(SYS_WINDOW_WINDOWED, auto_w, auto_h), "windowed applies");
    measure("windowed", &w, &h);
    check(w == (int)auto_w && h == (int)auto_h, "windowed takes the automatic size");

    check(apply(SYS_WINDOW_BORDERLESS, 0, 0), "borderless applies");
    measure("borderless", &w, &h);
    check(desktop && w == desktop->w && h == desktop->h, "borderless fills the desktop");

    check(apply(SYS_WINDOW_WINDOWED, auto_w, auto_h), "windowed applies after borderless");
    measure("windowed again", &w, &h);
    check(w == (int)auto_w && h == (int)auto_h, "windowed after borderless takes the automatic size");

    Sys_Shutdown();
    borderless_start();
    if (failures)
        (void)fprintf(stderr, "%d checks failed\n", failures);
    else
        puts("sys display: all checks passed");
    return failures ? 1 : 0;
}
