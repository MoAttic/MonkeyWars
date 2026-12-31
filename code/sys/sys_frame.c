/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys_frame.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_messagebox.h>
#include <SDL3/SDL_platform_defines.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_video.h>
#include <math.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "motech/status.h"
#include "sys_crash.h"
#include "sys_cvars.h"
#include "sys_live_apply.h"
#include "sys_perf.h"
#include "sys_play_clock.h"
#include "sys_process.h"
#include "sys_public.h"
#include "qcommon/com_format.h"

enum { SYS_PAUSED_POLL_NS = 50000000 };

static atomic_bool quit_requested;
static bool window_open;
static bool window_offscreen;
static SysPresentation present_now;
static int aspect_now;
static float refresh_now;           /* the display rate, 0 when unknown */
static atomic_bool refresh_changed; /* the window went to another display or its mode changed */
static SysFrameHooks hooks;
static SysFrameReconcileFn reconcile_fn;
static void *reconcile_user;

/**
 * Sets the rig calls of the frame loop.
 *
 * @param set The calls, copied. nullptr removes them.
 */
void Sys_FrameHooksSet(const SysFrameHooks *set) {
    hooks = set ? *set : (SysFrameHooks){0};
}

/**
 * The SDL event watch that turns a window close or an application quit into a quit request and notes a new display rate.
 *
 * @param user Unused.
 * @param event The event SDL raised, on any thread.
 * @return Always true, since a watch never filters.
 */
static bool SDLCALL quit_watch(void *user, SDL_Event *event) {
    (void)user;
    if (event->type == SDL_EVENT_QUIT || event->type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        Sys_FrameRequestQuit();
    else if (event->type == SDL_EVENT_WINDOW_DISPLAY_CHANGED || event->type == SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED)
        atomic_store(&refresh_changed, true);
    return true;
}

/**
 * Asks the frame loop to end after the current frame.
 */
void Sys_FrameRequestQuit(void) {
    atomic_store(&quit_requested, true);
}

/**
 * Tests the quit flag, the quit signal and a window close.
 *
 * @return True when the loop must end.
 */
bool Sys_FrameQuitRequested(void) {
    return atomic_load(&quit_requested) || Sys_WakeRequested();
}

/**
 * Reads the capabilities of the window.
 *
 * @param caps Receives the capabilities.
 * @return True when a window is open and answered.
 */
bool Sys_FrameCaps(SysFrameCaps *caps) {
    Sys_DisplayInfo info;
    if (!caps)
        return false;
    *caps = (SysFrameCaps){0};
    if (!window_open || !Sys_GetDisplayInfo(&info))
        return false;
    *caps = (SysFrameCaps){.refresh_hz = info.refresh_hz,
                           .vsync_available = !window_offscreen && info.vsync_available,
                           .vrr_available = !window_offscreen && info.vrr_available,
                           .software = info.software};
    return true;
}

/**
 * Reads the presentation in force.
 *
 * @return The presentation the last apply produced.
 */
SysPresentation Sys_FramePresentation(void) {
    return present_now;
}

/**
 * Asks the display for its rate. The question can wait for the compositor, so the loop asks only after a change.
 */
static void refresh_read(void) {
    Sys_DisplayInfo info;
    atomic_store(&refresh_changed, false);
    refresh_now = Sys_GetDisplayInfo(&info) && info.refresh_hz > 0.0f ? info.refresh_hz : 0.0f;
}

/** Asks the display for its rate again once the window went to another one or its mode changed. */
static void refresh_follow(void) {
    if (atomic_load(&refresh_changed))
        refresh_read();
}

/**
 * Reads what the window really is: its drawable size and its mode.
 *
 * @param out Receives the realized display.
 */
static void display_realized(SysDisplay *out) {
    uint32_t width = 0, height = 0;
    Sys_DisplayInfo info = {0};
    (void)Sys_VideoSize(&width, &height);
    (void)Sys_GetDisplayInfo(&info);
    *out = (SysDisplay){.width = width,
                        .height = height,
                        .mode = (int)info.mode,
                        .aspect_ratio = aspect_now};
}

/**
 * Moves the window to a mode and size when it is not there already.
 *
 * @param requested Wanted display.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the window took the change.
 */
static bool display_move(const SysDisplay *requested, char *error, size_t capacity) {
    SysDisplay current;
    display_realized(&current);
    uint32_t width = requested->width, height = requested->height;
    const bool automatic = requested->mode == SYS_FRAME_WINDOWED && !width && !height;
    if (automatic && !Sys_WindowAutoSize(&width, &height)) {
        Com_Text(error, capacity, "settings: the display gives no size for the automatic window");
        return false;
    }
    const bool other_size = width != current.width || height != current.height;
    const bool resize = requested->mode == SYS_FRAME_WINDOWED && other_size;
    if (requested->mode == current.mode && !resize)
        return true;
    const Sys_DisplayRequest change = {.mode = (Sys_WindowMode)requested->mode, .width = width, .height = height};
    return Sys_ApplyDisplay(&change, error, capacity);
}

/**
 * Applies a window mode and size.
 *
 * @param requested Wanted display.
 * @param effective Receives what the window realized.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the window took the change.
 */
bool Sys_FrameDisplayApply(const SysDisplay *requested, SysDisplay *effective, char *error, size_t capacity) {
    if (!window_open) {
        Com_Text(error, capacity, "the window is not open");
        return false;
    }
    if (!requested || !effective) {
        Com_Text(error, capacity, "settings: no display to apply");
        return false;
    }
    if (requested->aspect_ratio < 0 || requested->aspect_ratio >= SYS_ASPECT_CHOICES) {
        Com_Text(error, capacity, "settings: invalid %s", SYS_CVAR_ASPECT_RATIO);
        return false;
    }
    if (requested->mode < SYS_FRAME_WINDOWED || requested->mode > SYS_FRAME_FULLSCREEN) {
        Com_Text(error, capacity, "settings: invalid display mode");
        return false;
    }
    if (!display_move(requested, error, capacity))
        return false;
    aspect_now = requested->aspect_ratio;
    (void)Sys_SetRenderAspect(aspect_now); /* the choice is checked above */
    refresh_read();
    display_realized(effective);
    char step[128];
    static const char *const modes[] = {"windowed", "borderless", "fullscreen"};
    Com_Text(step, sizeof step, "Changed display (%s %ux%u)", modes[effective->mode % 3], effective->width,
             effective->height);
    Sys_CrashRecordStep(step);
    return true;
}

/**
 * Selects the swap mode: 0 shows each picture when it is ready, 1 waits for the display, 2 follows a variable refresh
 * display. A wait mode the window cannot do is refused with -1, so the caller reports it.
 *
 * @param mode Wanted mode.
 * @return The mode the window took, or -1 when it cannot do the one asked.
 */
static int set_swap(int mode) {
    Sys_DisplayInfo info;
    const bool known = Sys_GetDisplayInfo(&info);
    if (mode == 2) {
        if (known && info.vrr_available && Sys_SetPresentMode(SYS_PRESENT_IMMEDIATE))
            return 2;
        return -1;
    }
    if (mode == 1) {
        if (known && info.vsync_available && Sys_SetPresentMode(SYS_PRESENT_VSYNC))
            return 1;
        return -1;
    }
    /* No wait: immediate shows at once and tears, mailbox keeps the newest picture. Both are no wait modes. */
    if (Sys_SetPresentMode(SYS_PRESENT_IMMEDIATE) || Sys_SetPresentMode(SYS_PRESENT_MAILBOX))
        return 0;
    return -1;
}

/**
 * Tells whether a presentation names a cap and a swap mode that exist.
 *
 * @param requested Wanted presentation.
 * @return True for a policy of the list, a fixed cap in range and a variable refresh that waits for the display.
 */
static bool presentation_ok(const SysPresentation *requested) {
    if (requested->cap_policy < SYS_CAP_AUTO || requested->cap_policy > SYS_CAP_FIXED)
        return false;
    if (requested->vrr && !requested->vsync)
        return false;
    const bool in_range = requested->cap_hz >= SYS_FPS_CAP_HZ_MIN && requested->cap_hz <= SYS_FPS_CAP_HZ_MAX;
    return requested->cap_policy != SYS_CAP_FIXED || in_range;
}

/**
 * Applies the swap mode and the frame cap.
 *
 * @param requested Wanted presentation.
 * @param effective Receives the presentation in force.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the window took the change.
 */
bool Sys_FramePresentationApply(const SysPresentation *requested, SysPresentation *effective, char *error,
                                size_t capacity) {
    if (!window_open) {
        Com_Text(error, capacity, "the window is not open");
        return false;
    }
    if (!requested || !effective) {
        Com_Text(error, capacity, "settings: no presentation to apply");
        return false;
    }
    if (!presentation_ok(requested)) {
        Com_Text(error, capacity, "frame cap %d/%u or swap mode vsync %d vrr %d is not valid", requested->cap_policy,
                 requested->cap_hz, requested->vsync, requested->vrr);
        return false;
    }
    SysPresentation out = *requested;
    if (!window_offscreen) {
        int mode = 0;
        if (requested->vsync)
            mode = requested->vrr ? 2 : 1;
        if (set_swap(mode) != mode) {
            Com_Text(error, capacity, "Unsupported: %s %d and %s %d on this display", SYS_CVAR_VSYNC, requested->vsync,
                     SYS_CVAR_VRR, requested->vrr);
            return false;
        }
    } else if (requested->vsync || requested->vrr) {
        out.vsync = false;
        out.vrr = false;
    }
    present_now = out;
    *effective = out;
    return true;
}

/**
 * Sets the call the top of the frame loop makes to reconcile the settings.
 *
 * @param fn The call, nullptr removes it.
 * @param user Context passed to the call.
 */
void Sys_FrameReconcileSet(SysFrameReconcileFn fn, void *user) {
    reconcile_fn = fn;
    reconcile_user = user;
}

/* What the player's machine must offer for the GPU device (sys_gpu_sdl.c). */
#ifdef SDL_PLATFORM_WINDOWS
#define SYS_GPU_NEED "MonkeyWars needs Direct3D 12. Update Windows and the graphics driver."
#else
#define SYS_GPU_NEED "MonkeyWars needs Vulkan. Update the graphics driver."
#endif

/**
 * Says why the game cannot start: a line on stderr and, when a window is shown, an error dialog, since a game started
 * from a shortcut has no console and would otherwise end with nothing on screen.
 *
 * @param offscreen True when no window is shown, so no dialog is either.
 * @param what The step that failed.
 * @param cause The reason.
 */
static void open_failed(bool offscreen, const char *what, const char *cause) {
    (void)fprintf(stderr, "frame: %s: %s\n", what, cause);
    if (offscreen)
        return;
    char message[768];
    const int length = snprintf(message, sizeof message, "MonkeyWars could not start: %s.\n\n%s\n\n%s",
                                what, cause, SYS_GPU_NEED);
    if (length < 0) {
        (void)fprintf(stderr, "frame: cannot write the error dialog text\n");
        return;
    }
    if(!SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MonkeyWars", message, nullptr))
        (void)fprintf(stderr, "frame: cannot show the error dialog: %s\n", SDL_GetError());
}

/**
 * Opens the platform window and applies the display and presentation cvars to it. A window that cannot open is shown in an
 * error dialog unless it is offscreen or the startup task ended the start itself. A refused display or presentation setting is logged and the start goes on in the
 * window as it is.
 *
 * @param engine Engine whose cvars hold the settings.
 * @param offscreen True to draw into the offscreen video driver.
 * @return MOTECH_OK, or a negative MoTechStatus with the cause on stderr.
 */
int Sys_FrameOpen(MoTechEngine *engine, bool offscreen) {
    if (!engine)
        return MOTECH_ERR_CONTRACT;
    const MoTechCvarRegistry *cvars = motech_engine_cvars(engine);
    SysDisplay display;
    SysPresentation presentation;
    if (!SysLive_ReadDisplay(cvars, &display) || !SysLive_ReadPresentation(cvars, &presentation))
        return MOTECH_ERR_NOT_FOUND;
    const Sys_Config config = {.application_id = "monkeywars",
                               .window_title = "MonkeyWars",
                               .width = (int)display.width,
                               .height = (int)display.height,
                               /* The start unpacks and prewarms inside Sys_Init, so the window opens in the player's mode. */
                               .mode = offscreen ? SYS_WINDOW_WINDOWED : (Sys_WindowMode)display.mode,
                               .headless = false,
                               .offscreen = offscreen};
    if (!Sys_Init(&config)) {
        if (Sys_VideoStartupEnded())
            return MOTECH_ERR_IO;
        char cause[256];
        Sys_GetLastError(cause, sizeof cause);
        open_failed(offscreen, "cannot open the window", cause[0] ? cause : SDL_GetError());
        return MOTECH_ERR_IO;
    }
    window_open = true;
    window_offscreen = offscreen;
    refresh_read();
    atomic_store(&quit_requested, false);
    char error[256];
    if (!SDL_AddEventWatch(quit_watch, nullptr)) {
        SDL_strlcpy(error, SDL_GetError(), sizeof error);
        Sys_FrameClose();
        open_failed(offscreen, "cannot watch the window close", error);
        return MOTECH_ERR_IO;
    }
    /* An offscreen run applies no display, so the shape of its picture is set here. */
    if (Sys_SetRenderAspect(display.aspect_ratio))
        aspect_now = display.aspect_ratio;
    SysDisplay effective;
    /* Every display is applied, a plain window at its own size included: a compositor may hand a new window a size of
     * its own, and only the apply sets the requested size on the window and waits for the platform to take it. */
    if (!offscreen && !Sys_FrameDisplayApply(&display, &effective, error, sizeof error))
        (void)fprintf(stderr, "frame: the saved display is refused, keeping the current window: %s\n", error);
    SysPresentation applied;
    if (!Sys_FramePresentationApply(&presentation, &applied, error, sizeof error)) {
        /* A new window waits for the display, so the pacing follows that. */
        present_now = (SysPresentation){.vsync = !offscreen};
        (void)fprintf(stderr, "frame: the saved presentation is refused, keeping the current one: %s\n", error);
    }
    char renderer[64] = "";
    size_t monitors = 0;
    (void)Sys_GetTopology(nullptr, 0, &monitors, renderer, sizeof renderer, nullptr, 0);
    Sys_CrashSetGraphics(SDL_GetCurrentVideoDriver(), renderer);
    return MOTECH_OK;
}

/**
 * Closes the window and stops the platform.
 */
void Sys_FrameClose(void) {
    if (!window_open)
        return;
    SDL_RemoveEventWatch(quit_watch, nullptr);
    Sys_Shutdown();
    window_open = false;
}

/**
 * Picks the pictures a second the loop paces to. Every render presents a picture, so the simulation rate never caps the
 * pictures. With the unlock the cap policy decides. Without it the display rate does. A vsync swap that waits for the
 * display paces itself.
 *
 * @return Pictures a second, or 0 for no wait.
 */
static unsigned cap_hz(void) {
    if (present_now.unlock && present_now.cap_policy == SYS_CAP_FIXED)
        return present_now.cap_hz;
    const bool uncapped = present_now.unlock && present_now.cap_policy == SYS_CAP_MAX;
    if (uncapped || present_now.vsync)
        return 0;
    return (unsigned)lroundf(refresh_now);
}

/**
 * Gives the time between two pictures as they reach the screen: the slots of the pacing wait, or the refreshes a vsync swap
 * waits for when they are the slower of the two.
 *
 * @return Nanoseconds, or 0 when the pictures come at no fixed rate.
 */
static double picture_period_ns(void) {
    const double paced = (double)(cap_hz());
    const double shown = present_now.vsync && !present_now.vrr ? (double)refresh_now : 0.0;
    const double hz = paced > 0.0 && shown > 0.0 ? fmin(paced, shown) : fmax(paced, shown);
    return hz > 0.0 ? 1e9 / hz : 0.0;
}

/**
 * Steps the engine by one picture, at the rate the pictures have now.
 *
 * @param engine The engine.
 * @return The ticks that ran, or a negative status.
 */
static int picture_step(MoTechEngine *engine) {
    const double period = picture_period_ns();
    Sys_PlayClockPicture(period > 0.0 ? period : motech_engine_fixed_dt(engine) * 1e9);
    const int named = motech_engine_set_picture_period(engine, period);
    return named == MOTECH_OK ? motech_engine_frame(engine) : named;
}

/**
 * Waits for the slot of the next picture. A picture that ran late is shown at once and never pushes later slots back.
 *
 * @param deadline Deadline of the previous slot in nanoseconds, 0 before the first.
 * @param hz Pictures a second, 0 for no wait.
 * @return The deadline of the slot just waited for.
 */
static uint64_t pace(uint64_t deadline, unsigned hz) {
    if (!hz)
        return 0;
    const uint64_t now = Sys_Nanoseconds();
    const uint64_t period = UINT64_C(1000000000) / hz;
    deadline = deadline ? deadline + period : now + period;
    if (deadline < now)
        deadline = now;
    Sys_SleepUntil(deadline);
    return deadline;
}

/**
 * Applies every setting written since the last frame. It is the one seam, before any input, simulation or draw.
 *
 * @return MOTECH_OK, or the status of settings in an unknown state.
 */
static int frame_reconcile(void) {
    const int reconciled = reconcile_fn ? reconcile_fn(reconcile_user) : MOTECH_OK;
    if (reconciled >= 0)
        return MOTECH_OK;
    (void)fprintf(stderr, "frame: the live settings are in an unknown state: %s\n", motech_status_name(reconciled));
    return reconciled;
}

/**
 * Reads the input of a frame and hands it to the engine.
 *
 * @param engine Booted engine.
 */
static void frame_input(MoTechEngine *engine) {
    refresh_follow();
    if (hooks.interval)
        hooks.interval();
    Sys_Input polled;
    if (Sys_PollInput(&polled) && polled.quit)
        Sys_FrameRequestQuit();
    (void)motech_engine_pump_input(engine);
}

/**
 * Simulates and draws one frame. A rig that sets the pace gives the engine exact steps: one tick a frame, or speed ticks a
 * frame.
 *
 * @param engine Booted engine.
 * @param speed Ticks a frame of the rig, 1 for the pace of the clock.
 * @param lockstep True when a capture takes one tick a frame.
 * @return Ticks run, or a negative MoTechStatus.
 */
static int frame_ticks(MoTechEngine *engine, unsigned speed, bool lockstep) {
    if (speed == 1u && !lockstep)
        return picture_step(engine);
    const double fixed_dt = motech_engine_fixed_dt(engine);
    int ticks = 0;
    for (unsigned step = 0; step < (speed ? speed : 1u) && ticks >= 0; ++step) {
        const int ran = motech_engine_advance(engine, fixed_dt);
        ticks = ran < 0 ? ran : ticks + ran;
    }
    return ticks;
}

/**
 * Tells the hooks what a frame ran.
 *
 * @param ticks Ticks of the frame.
 */
static void frame_report(int ticks) {
    if (hooks.picture)
        hooks.picture(ticks == 0);
    if (!hooks.simulated)
        return;
    for (int tick = 0; tick < ticks; ++tick)
        hooks.simulated(1);
    if (ticks == 0)
        hooks.simulated(0);
}

/**
 * Runs frames until a quit.
 *
 * @param engine Booted engine.
 * @param lockstep True when a capture takes one tick a frame.
 * @return MOTECH_OK after a quit, or a negative MoTechStatus when a frame failed.
 */
static int frame_loop(MoTechEngine *engine, bool lockstep) {
    const double fixed_hz = 1.0 / motech_engine_fixed_dt(engine);
    uint64_t deadline = 0;
    while (!Sys_FrameQuitRequested()) {
        const int reconciled = frame_reconcile();
        if (reconciled != MOTECH_OK)
            return reconciled;
        frame_input(engine);
        if (Sys_VideoPaused()) {
            Sys_CrashFrame();
            Sys_SleepUntil(Sys_Nanoseconds() + SYS_PAUSED_POLL_NS);
            deadline = 0;
            continue;
        }
        const unsigned speed = hooks.speed ? hooks.speed() : 1u;
        const int ticks = frame_ticks(engine, speed, lockstep);
        if (ticks < 0) {
            (void)fprintf(stderr, "frame: the engine frame failed: %s\n", motech_status_name(ticks));
            return ticks;
        }
        frame_report(ticks);
        Sys_CrashFrame();
        if (speed == 0u)
            deadline = 0;
        else
            deadline = pace(deadline, lockstep ? (unsigned)lround(fixed_hz) : cap_hz());
        Sys_PerfFrame(Sys_Nanoseconds());
    }
    return MOTECH_OK;
}

/**
 * Runs the frame loop on the calling thread.
 *
 * @param engine Booted engine.
 * @return MOTECH_OK after a quit, or a negative MoTechStatus when a frame failed.
 */
int Sys_FrameRun(MoTechEngine *engine) {
    if (!engine)
        return MOTECH_ERR_CONTRACT;
    Sys_CrashSetActivity("running");
    int perf_log = 0;
    if (Sys_CvarInt(motech_engine_cvars(engine), SYS_CVAR_PERF_LOG, &perf_log) != MOTECH_OK)
        perf_log = 0;
    Sys_PerfSet(perf_log != 0);
    if (hooks.live_open)
        hooks.live_open();
    const bool lockstep = hooks.lockstep && hooks.lockstep();
    const int result = frame_loop(engine, lockstep);
    Sys_PerfSet(false);
    if (hooks.live_close)
        hooks.live_close();
    return result;
}
