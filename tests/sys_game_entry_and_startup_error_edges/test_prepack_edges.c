/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prepack screen's refusals to show (sys/sys_prepack.c): no display, no window, no renderer and a
 * present that fails, and the wait of a window too small to draw. The game window and the SDL calls that fail are link time
 * stubs. */
#include <SDL3/SDL.h>

#include "edge_support.h"
#include "sys/sys_prepack.h"
#include "sys/sys_public.h"

static struct {
    bool in_game, present_ok, window_ok, renderer_ok, size_zero;
    uint32_t width, height;
    int presents, windows;
    uint64_t pixels;
} stub;

static void stub_reset(void) {
    memset(&stub, 0, sizeof stub);
    stub.present_ok = stub.window_ok = stub.renderer_ok = true;
}

EDGE_STUB(SDL_Window *, Sys_Window, void) {
    static int window;
    /* In game the presenter only asks SDL for the size of this window, which the stub below
     * answers. */
    return stub.in_game ? (SDL_Window *)&window : nullptr;
}

EDGE_STUB(bool, SDL_GetWindowSize, SDL_Window *window, int *width, int *height) {
    (void)window;
    *width = (int)stub.width;
    *height = (int)stub.height;
    return true;
}

EDGE_STUB(bool, Sys_VideoSize, uint32_t *width, uint32_t *height) {
    *width = stub.width;
    *height = stub.height;
    return true;
}

EDGE_STUB(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    *info = (Sys_DisplayInfo){.monitor_count = 1, .max_texture = 16384};
    return true;
}

EDGE_STUB(bool, Sys_VideoPresentRgba, const uint8_t *rgba, uint32_t width, uint32_t height) {
    ++stub.presents;
    stub.pixels = edge_hash(UINT64_C(0xcbf29ce484222325), rgba, (size_t)width * height * 4u);
    return stub.present_ok;
}

/* No gamepads: opening the subsystem scans the host's devices, which a test must not depend on. */
EDGE_REAL(bool, SDL_InitSubSystem, SDL_InitFlags flags);
EDGE_STUB(bool, SDL_InitSubSystem, SDL_InitFlags flags) {
    return !(flags & SDL_INIT_GAMEPAD) && real_SDL_InitSubSystem(flags);
}

/* The presenter's window is a token, and its renderer draws into memory: no window of any driver is made. Each window
 * given out is taken back. */
static int window_token;
static SDL_Surface *canvas;

EDGE_STUB(SDL_Window *, SDL_CreateWindow, const char *title, int width, int height,
          SDL_WindowFlags flags) {
    (void)title;
    (void)flags;
    ++stub.windows;
    if (!stub.window_ok)
        return nullptr;
    Test_Check(!canvas, "one window at a time");
    canvas = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
    Test_Check(canvas != nullptr, "the canvas of the window");
    return (SDL_Window *)&window_token;
}

EDGE_STUB(SDL_Renderer *, SDL_CreateRenderer, SDL_Window *window, const char *name) {
    (void)name;
    Test_Check(window == (SDL_Window *)&window_token, "the renderer is asked for the window");
    return stub.renderer_ok ? SDL_CreateSoftwareRenderer(canvas) : nullptr;
}

EDGE_STUB(void, SDL_DestroyWindow, SDL_Window *window) {
    Test_Check(window == (SDL_Window *)&window_token && canvas, "the window given out is destroyed");
    SDL_DestroySurface(canvas);
    canvas = nullptr;
}

EDGE_STUB(bool, SDL_GetWindowSizeInPixels, SDL_Window *window, int *width, int *height) {
    (void)window;
    *width = *height = stub.size_zero ? 0 : 63;
    return true;
}

static const SysPrepackScreen screen = {
    .title = "Game data needed", .primary = "Select ROM", .secondary = "Quit"};

/* Queues a quit, which ends the next screen that waits. The events must be up before it. */
static void queue_quit(void) {
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    Test_Check(SDL_PushEvent(&quit), "push the quit");
}

/* A video driver that does not exist, then one with no window or no renderer to give. */
static void no_window(void) {
    stub_reset();
    /* SDL reads its environment once, so the driver is named by a hint that stands over it. */
    Test_Check(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "no-such-driver", SDL_HINT_OVERRIDE), "a driver by hint");
    Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_NONE, "no display");
    Test_Check(!Sys_PrepackNotice("title", "text", true), "a notice with no display says so");
    Test_Check(stub.windows == 0, "no window is asked of a display that did not open");
    Test_Check(Sys_PrepackShow(nullptr) == SYS_PREPACK_NONE, "no screen");

    Test_Check(SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE), "a driver by hint");
    stub.window_ok = false;
    Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_NONE && !SDL_WasInit(SDL_INIT_VIDEO),
               "no window");
    stub.window_ok = true;
    stub.renderer_ok = false;
    Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_NONE && !SDL_WasInit(SDL_INIT_VIDEO),
               "no renderer");
    stub.renderer_ok = true;
    Test_Check(real_SDL_InitSubSystem(SDL_INIT_EVENTS), "events");
    for (int zero = 0; zero < 2; ++zero) {
        stub.size_zero = zero != 0;
        queue_quit();
        Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_CANCEL && !SDL_WasInit(SDL_INIT_VIDEO),
                   "a window of its own with no drawable size waits for the quit");
    }
    SDL_QuitSubSystem(SDL_INIT_EVENTS);
    Test_Check(SDL_ResetHint(SDL_HINT_VIDEO_DRIVER), "the driver of the machine again");
}

static int press_draws;
static Uint32 press_event; /* what the player does once the picture is up */

static void press_draw(void) {
    SDL_Event event = {.type = press_event};
    if (++press_draws == 2)
        Test_Check(SDL_PushEvent(&event), "push the press");
}

/* A press made before the picture is up does not count, a later one and a closed window end the wait. */
static void wait_press(void) {
    static const Uint32 presses[] = {SDL_EVENT_KEY_DOWN, SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                     SDL_EVENT_FINGER_DOWN};
    SDL_Event stale = {.type = SDL_EVENT_KEY_DOWN};
    for (size_t i = 0; i < sizeof presses / sizeof presses[0]; ++i) {
        Test_Check(SDL_PushEvent(&stale), "push a stale press");
        press_draws = 0;
        press_event = presses[i];
        Test_Check(Sys_PrepackWaitPress(press_draw) && press_draws == 2, "a press after the picture ends the wait");
    }
    Test_Check(SDL_PushEvent(&stale), "push a stale press");
    press_draws = 0;
    press_event = SDL_EVENT_QUIT;
    Test_Check(!Sys_PrepackWaitPress(press_draw) && press_draws == 2, "a closed window is no press");
}

static uint64_t game_window(void) {
    stub_reset();
    stub.in_game = true;
    Test_Check(real_SDL_InitSubSystem(SDL_INIT_EVENTS), "events");
    static const uint32_t sizes[][2] = {{0, 0}, {63, 64}, {64, 63}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        stub.width = sizes[i][0];
        stub.height = sizes[i][1];
        queue_quit();
        Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_CANCEL && stub.presents == 0,
                   "a window too small to draw presents nothing and waits");
    }

    stub.width = 320;
    stub.height = 200;
    SysPrepackScreen bad = screen;
    bad.title = "bell \a";
    Test_Check(Sys_PrepackShow(&bad) == SYS_PREPACK_NONE && stub.presents == 0,
               "a screen the font cannot draw");
    stub.present_ok = false;
    Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_NONE && stub.presents == 1,
               "a present that fails");

    /* The smallest drawable frame, ended by a quit that is already queued. */
    stub.present_ok = true;
    stub.width = stub.height = 64;
    queue_quit();
    Test_Check(Sys_PrepackShow(&screen) == SYS_PREPACK_CANCEL, "a quit cancels the screen");
    Test_Check(Sys_Window() != nullptr, "the game window is not closed by the screen");
    wait_press();
    SDL_Quit();
    return stub.pixels;
}

static int scenario(void *context) {
    (void)context;
    no_window();
    const uint64_t pixels = game_window();
    (void)printf("frame %016llx\n", (unsigned long long)pixels);
    return 0;
}

int main(void) {
    edge_begin();
    static char first[EDGE_OUTPUT], second[EDGE_OUTPUT];
    const int a = edge_run(scenario, nullptr, 0xA5, first, sizeof first);
    if (a)
        (void)fprintf(stderr, "%s", first);
    Test_Check(a == 0, "the prepack scenario");
    const int b = edge_run(scenario, nullptr, 0x5A, second, sizeof second);
    if (b || strcmp(first, second) != 0)
        (void)fprintf(stderr, "--- 0xA5\n%s--- 0x5A\n%s", first, second);
    Test_Check(b == 0 && strcmp(first, second) == 0, "poisoned fresh runs draw and say the same");
    edge_cleanup();
    return 0;
}
