/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The refusals of the window and the frame loop (sys/sys_frame.c). The window, where one is needed,
 * is a set of link time stubs, so no display is opened. */
#include <SDL3/SDL.h>

#include "../test_text.h"
#include "edge_support.h"
#include "motech/config.h"
#include "motech/engine.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "sys/sys_engine.h"
#include "sys/sys_frame.h"
#include "sys/sys_public.h"

static struct {
    bool init_ok, apply_ok, present_ok, watch_ok, paused;
    uint32_t width, height;
    int shutdowns, watches;
} window;

static void window_reset(void) {
    memset(&window, 0, sizeof window);
    window.init_ok = window.apply_ok = window.present_ok = window.watch_ok = true;
}

EDGE_REAL(bool, Sys_Init, const Sys_Config *config);
EDGE_STUB(bool, Sys_Init, const Sys_Config *config) {
    return getenv("SDL_VIDEODRIVER") ? real_Sys_Init(config) : window.init_ok;
}

EDGE_STUB(void, Sys_Shutdown, void) {
    ++window.shutdowns;
}

EDGE_STUB(bool, Sys_GetDisplayInfo, Sys_DisplayInfo *info) {
    *info = (Sys_DisplayInfo){0};
    info->vsync_available = true;
    info->vrr_available = true;
    info->paused = window.paused;
    return true;
}

EDGE_STUB(bool, Sys_VideoPaused, void) {
    return window.paused;
}

EDGE_STUB(bool, Sys_VideoSize, uint32_t *width, uint32_t *height) {
    *width = window.width;
    *height = window.height;
    return window.width && window.height;
}

static int shaped; /* the choice the video was last told */
EDGE_STUB(bool, Sys_SetRenderAspect, int choice) {
    shaped = choice;
    return true;
}

EDGE_STUB(bool, Sys_ApplyDisplay, const Sys_DisplayRequest *request, char *error, size_t capacity) {
    (void)request;
    if (!window.apply_ok) {
        Test_Text(error, capacity, "stub display refused");
        return false;
    }
    return true;
}

EDGE_STUB(bool, Sys_SetPresentMode, Sys_PresentMode mode) {
    (void)mode;
    return window.present_ok;
}

EDGE_STUB(bool, Sys_PollInput, Sys_Input *input) {
    *input = (Sys_Input){0};
    return true;
}

/* The paused loop's poll wait has nothing to wait for here. */
EDGE_STUB(void, Sys_SleepUntil, uint64_t deadline_ns) {
    (void)deadline_ns;
}

EDGE_REAL(bool, SDL_AddEventWatch, SDL_EventFilter filter, void *user);
EDGE_STUB(bool, SDL_AddEventWatch, SDL_EventFilter filter, void *user) {
    ++window.watches;
    return window.watch_ok && real_SDL_AddEventWatch(filter, user);
}

static MoTechEngine *make_engine(bool with_cvars) {
    /* MOTECH_TABLE_HEADER, written out with an unsigned shift count. */
    const MoTechEngineConfig config = {
        .table = {(uint32_t)sizeof(MoTechEngineConfig), MOTECH_ABI_MAJOR << 16u | MOTECH_ABI_MINOR},
        .tick_rate = SYS_ENGINE_TICK_RATE,
        .fs = motech_fs_host()};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine != nullptr, "engine");
    Test_Check(!with_cvars || Sys_CvarsRegister(motech_engine_cvars(engine)) == MOTECH_OK, "cvars");
    return engine;
}

static void closed_window(void) {
    char error[256] = "";
    SysDisplay display = {.width = 640, .height = 480}, got;
    SysPresentation presentation = {0}, applied;
    SysFrameCaps caps;
    memset(&caps, 0xA5, sizeof caps);
    Test_Check(Sys_FrameOpen(nullptr, false) == MOTECH_ERR_CONTRACT, "open with no engine");
    Test_Check(Sys_FrameRun(nullptr) == MOTECH_ERR_CONTRACT, "run with no engine");
    Test_Check(!Sys_FrameDisplayApply(&display, &got, error, sizeof error) &&
                   strstr(error, "not open"),
               "no display");
    Test_Check(!Sys_FramePresentationApply(&presentation, &applied, error, sizeof error) &&
                   strstr(error, "not open"),
               "no presentation");
    Test_Check(!Sys_FrameCaps(&caps) && !caps.software && caps.refresh_hz <= 0.0f,
               "no capabilities, and zeroed");
    Test_Check(!Sys_FrameCaps(nullptr), "no place for capabilities");
    Sys_FrameClose();
    Test_Check(window.shutdowns == 0, "closing a closed window does nothing");

    MoTechEngine *bare = make_engine(false);
    Test_Check(Sys_FrameOpen(bare, false) == MOTECH_ERR_NOT_FOUND,
               "settings that are not registered");
    motech_engine_destroy(bare);
}

/* The real platform with a video driver that does not exist. */
static void no_display(void) {
    Test_Check(!setenv("SDL_VIDEODRIVER", "no-such-driver", 1), "environment");
    MoTechEngine *engine = make_engine(true);
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_ERR_IO, "no display to open");
    Test_Check(window.watches == 0, "nothing watches a window that never opened");
    motech_engine_destroy(engine);
    Test_Check(!unsetenv("SDL_VIDEODRIVER"), "environment");
}

static void refused_open(void) {
    MoTechEngine *engine = make_engine(true);
    window_reset();
    window.init_ok = false;
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_ERR_IO && window.shutdowns == 0,
               "the platform did not start");
    window_reset();
    window.watch_ok = false;
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_ERR_IO && window.shutdowns == 1,
               "no watch closes the window");
    SysFrameCaps caps;
    Test_Check(!Sys_FrameCaps(&caps), "the window stayed closed");
    /* A fullscreen apply that fails or never settles leaves the game running in the window it has. */
    window_reset();
    window.apply_ok = false;
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "r_fullscreen", "1") == MOTECH_OK, "a saved fullscreen");
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_OK && window.shutdowns == 0 && Sys_FrameCaps(&caps),
               "a refused display keeps the window");
    Test_Check(!strcmp(Sys_CvarText(motech_engine_cvars(engine), "r_fullscreen"), "1"), "the saved setting stays");
    Sys_FrameClose();
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "r_fullscreen", "0") == MOTECH_OK, "windowed again");
    window_reset();
    window.present_ok = false;
    Test_Check(Sys_FrameOpen(engine, false) == MOTECH_OK && window.shutdowns == 0,
               "a refused presentation keeps the window");
    Test_Check(Sys_FramePresentation().vsync && !Sys_FramePresentation().vrr, "pacing follows the new window");
    Sys_FrameClose();
    motech_engine_destroy(engine);
}

/* A window with no drawable area, then a one pixel one. */
static void tiny_drawable(void) {
    MoTechEngine *engine = make_engine(true);
    for (uint32_t side = 0; side < 2; ++side) {
        window_reset();
        window.width = window.height = side;
        Test_Check(Sys_FrameOpen(engine, false) == MOTECH_OK, "a tiny window opens");
        char error[256] = "";
        SysDisplay want = {.width = 1, .height = 1}, got;
        memset(&got, 0x5A, sizeof got);
        Test_Check(Sys_FrameDisplayApply(&want, &got, error, sizeof error),
                   "a tiny display applies");
        Test_Check(got.width == side && got.height == side, "what the window realized is reported");
        want.aspect_ratio = SYS_ASPECT_CHOICES - 1;
        Test_Check(Sys_FrameDisplayApply(&want, &got, error, sizeof error) && shaped == want.aspect_ratio &&
                       got.aspect_ratio == want.aspect_ratio,
                   "the picture takes the shape the display asks for");
        want.aspect_ratio = 0;
        want.mode = SYS_FRAME_FULLSCREEN + 1;
        Test_Check(!Sys_FrameDisplayApply(&want, &got, error, sizeof error),
                   "an unknown mode is refused");
        want.mode = SYS_FRAME_WINDOWED;
        want.aspect_ratio = -1;
        Test_Check(!Sys_FrameDisplayApply(&want, &got, error, sizeof error),
                   "an unknown aspect is refused");
        want.aspect_ratio = SYS_ASPECT_CHOICES;
        Test_Check(!Sys_FrameDisplayApply(&want, &got, error, sizeof error) && shaped == SYS_ASPECT_CHOICES - 1,
                   "a refused aspect changes no picture");
        Test_Check(!Sys_FrameDisplayApply(nullptr, &got, error, sizeof error), "no display asked");
        Sys_FrameClose();
        Test_Check(window.shutdowns == 1, "closed once");
    }
    window_reset();
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK, "offscreen opens with no display apply");
    Test_Check(!Sys_FramePresentation().vsync && !Sys_FramePresentation().vrr,
               "offscreen never waits");
    char error[256] = "";
    SysPresentation bad = {.cap_policy = SYS_CAP_FIXED, .cap_hz = 0}, got;
    Test_Check(!Sys_FramePresentationApply(&bad, &got, error, sizeof error),
               "a zero frame cap is refused");
    bad = (SysPresentation){.vrr = true};
    Test_Check(!Sys_FramePresentationApply(&bad, &got, error, sizeof error),
               "vrr without vsync is refused");
    Test_Check(!Sys_FramePresentationApply(nullptr, &got, error, sizeof error),
               "no presentation asked");
    Sys_FrameClose();
    motech_engine_destroy(engine);
}

static int opened, closed, frames;

static void hook_open(void) {
    ++opened;
}
static void hook_close(void) {
    ++closed;
}

static int reconcile_unknown(void *user) {
    (void)user;
    return MOTECH_ERR_UNSUPPORTED;
}

static int reconcile_then_quit(void *user) {
    if (++frames == 2) {
        SDL_Event event = {.type = *(const uint32_t *)user};
        Test_Check(SDL_PushEvent(&event), "push the quit");
    }
    return MOTECH_OK;
}

static void early_end(void) {
    Test_Check(SDL_InitSubSystem(SDL_INIT_EVENTS), "events");
    MoTechEngine *engine = make_engine(true);
    static const SysFrameHooks rig = {.live_open = hook_open, .live_close = hook_close};
    Sys_FrameHooksSet(&rig);

    window_reset();
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK, "open");
    Sys_FrameReconcileSet(reconcile_unknown, nullptr);
    Test_Check(Sys_FrameRun(engine) == MOTECH_ERR_UNSUPPORTED,
               "an unknown live state ends the loop");
    Test_Check(opened == 1 && closed == 1, "the rig is closed on a failed run");

    /* The engine never booted, so its first frame fails. */
    Sys_FrameReconcileSet(nullptr, nullptr);
    Test_Check(Sys_FrameRun(engine) < 0 && closed == 2, "a failed engine frame ends the loop");

    /* A quit that arrives before the first frame. */
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    Test_Check(SDL_PushEvent(&quit) && Sys_FrameQuitRequested(), "the watch saw the quit");
    Sys_FrameReconcileSet(reconcile_unknown, nullptr);
    Test_Check(Sys_FrameRun(engine) == MOTECH_OK && closed == 3, "no frame runs after a quit");
    Sys_FrameClose();

    /* A new window starts with no quit asked, and a close request ends a paused loop. */
    window.paused = true;
    Test_Check(Sys_FrameOpen(engine, true) == MOTECH_OK && !Sys_FrameQuitRequested(),
               "the quit does not carry over");
    uint32_t type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    Sys_FrameReconcileSet(reconcile_then_quit, &type);
    Test_Check(Sys_FrameRun(engine) == MOTECH_OK && frames == 2 && closed == 4,
               "a window close ends the loop");

    Sys_FrameReconcileSet(nullptr, nullptr);
    Sys_FrameHooksSet(nullptr);
    Sys_FrameClose();
    motech_engine_destroy(engine);
    SDL_Quit();
}

static int scenario(void *context) {
    (void)context;
    opened = closed = frames = 0;
    window_reset();
    closed_window();
    no_display();
    refused_open();
    tiny_drawable();
    early_end();
    return 0;
}

int main(void) {
    edge_begin();
    static char first[EDGE_OUTPUT], second[EDGE_OUTPUT];
    /* The crash breadcrumbs are logged once a process: the two compared runs both follow this one. */
    Test_Check(edge_run(scenario, nullptr, 0x00, first, sizeof first) == 0, "the frame scenario starts");
    const int a = edge_run(scenario, nullptr, 0xA5, first, sizeof first);
    if (a)
        (void)fprintf(stderr, "%s", first);
    Test_Check(a == 0, "the frame scenario");
    const int b = edge_run(scenario, nullptr, 0x5A, second, sizeof second);
    if (b || strcmp(first, second) != 0)
        (void)fprintf(stderr, "--- 0xA5\n%s--- 0x5A\n%s", first, second);
    Test_Check(b == 0 && !strcmp(first, second), "poisoned fresh runs say the same");
    edge_cleanup();
    return 0;
}
