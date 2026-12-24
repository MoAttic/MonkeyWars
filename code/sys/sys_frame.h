/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The window and the frame loop: opens the platform window, applies display and presentation settings and drives
 * motech_engine_pump_input and motech_engine_frame on the simulation thread until a quit is asked.
 */
#ifndef SYS_FRAME_H
#define SYS_FRAME_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/engine.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The window modes in menu order. They equal the values of Sys_WindowMode and the r_fullscreen cvar. */
typedef enum SysWindowKind {
    SYS_FRAME_WINDOWED = 0,
    SYS_FRAME_BORDERLESS = 1,
    SYS_FRAME_FULLSCREEN = 2
} SysWindowKind;

/** The frame cap policies of r_fpsCap. */
typedef enum SysCapPolicy {
    SYS_CAP_AUTO = 0, /* the display refresh rate */
    SYS_CAP_MAX = 1,  /* no limit */
    SYS_CAP_FIXED = 2 /* cap_hz */
} SysCapPolicy;

/** The window the display cvars describe. */
typedef struct SysDisplay {
    unsigned width;       /* window width in pixels */
    unsigned height;      /* window height in pixels */
    int mode;             /* SysWindowKind */
    int render_scale;     /* percent of the window size */
    int aspect_ratio;     /* 0 auto, then 1 to 4 for the fixed ratios in menu order */
} SysDisplay;

/** How pictures reach the screen and how often. */
typedef struct SysPresentation {
    bool unlock;      /* draw interpolated pictures between simulation ticks */
    bool vsync;       /* wait for the display refresh */
    bool vrr;         /* follow a variable refresh display, needs vsync */
    int cap_policy;   /* SysCapPolicy */
    unsigned cap_hz;  /* the fixed cap, 0 unless the policy is SYS_CAP_FIXED */
} SysPresentation;

/** What the window can do right now. */
typedef struct SysFrameCaps {
    float refresh_hz;       /* the display rate, 0 when unknown */
    bool vsync_available;
    bool vrr_available;
    bool software;          /* a software rasterizer draws */
} SysFrameCaps;

/**
 * Opens the platform window and applies the display and presentation cvars to it.
 * @param engine Booted or not yet booted engine whose cvars hold the settings.
 * @param offscreen True to draw into the offscreen video driver without a visible window.
 * @return MOTECH_OK, or a negative MoTechStatus with the cause on stderr.
 */
[[nodiscard]] int Sys_FrameOpen(MoTechEngine *engine, bool offscreen);

/**
 * Runs the frame loop on the calling thread: input, one engine frame, then the pacing wait, until a quit is asked by the
 * window, a signal, the quit command or Sys_FrameRequestQuit.
 * @param engine Booted engine.
 * @return MOTECH_OK after a quit, or a negative MoTechStatus when a frame failed.
 */
[[nodiscard]] int Sys_FrameRun(MoTechEngine *engine);

/**
 * Closes the window and stops the platform.
 */
void Sys_FrameClose(void);

/**
 * Asks the frame loop to end after the current frame. Safe from any thread.
 */
void Sys_FrameRequestQuit(void);

/**
 * Tests whether a quit was asked.
 * @return True after Sys_FrameRequestQuit, a window close or a quit signal.
 */
bool Sys_FrameQuitRequested(void);

/**
 * Applies a window mode, size and render scale. A refused change leaves the window as it was.
 * @param requested Wanted display.
 * @param effective Receives what the window realized.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the window took the change.
 */
[[nodiscard]] bool Sys_FrameDisplayApply(const SysDisplay *requested, SysDisplay *effective, char *error,
                                         size_t capacity);

/**
 * Applies the swap mode and the frame cap. A swap mode the window cannot present is refused, never swapped for another.
 * @param requested Wanted presentation.
 * @param effective Receives the presentation in force.
 * @param error Receives the refusal text.
 * @param capacity Size of the error buffer.
 * @return True when the window took the change.
 */
[[nodiscard]] bool Sys_FramePresentationApply(const SysPresentation *requested, SysPresentation *effective,
                                              char *error, size_t capacity);

/**
 * Reads the display and presentation capabilities of the window.
 * @param caps Receives the capabilities.
 * @return True when a window is open.
 */
[[nodiscard]] bool Sys_FrameCaps(SysFrameCaps *caps);

/**
 * Reads the presentation in force.
 * @return The presentation the last apply produced.
 */
SysPresentation Sys_FramePresentation(void);

/** The calls a rig makes into the frame loop. A nullptr member is a call the rig does not take. */
typedef struct SysFrameHooks {
    void (*live_open)(void);               /* the loop starts */
    void (*live_close)(void);              /* the loop ends, on every path */
    void (*interval)(void);                /* before each frame */
    void (*picture)(int interpolated);     /* after each frame, interpolated is 1 when no simulation tick ran */
    void (*simulated)(int live);           /* once per simulation tick of a frame, or once with 0 when none ran */
    unsigned (*speed)(void);               /* 1 real time, 0 one tick a frame unpaced, more ticks a frame */
    bool (*lockstep)(void);                /* true paces one tick a picture in real time. The same answer all run */
} SysFrameHooks;

/**
 * The call the top of every frame makes before input, simulation or draw, to apply the settings written since the last
 * frame.
 * @param user The context given to Sys_FrameReconcileSet.
 * @return MOTECH_OK, or a negative MoTechStatus when the live state is unknown and the loop must end.
 */
typedef int (*SysFrameReconcileFn)(void *user);

/**
 * Sets the reconcile call of the frame loop.
 * @param fn The call, nullptr removes it.
 * @param user Context passed to the call.
 */
void Sys_FrameReconcileSet(SysFrameReconcileFn fn, void *user);

/**
 * Sets the rig calls of the frame loop.
 * @param hooks The calls, copied. nullptr removes them.
 */
void Sys_FrameHooksSet(const SysFrameHooks *hooks);

#ifdef __cplusplus
}
#endif

#endif
