/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_HOST_H
#define R_HOST_H

#include "renderer/r_translate.h"
#include "r_frame_interp.h"
#include "r_list_present.h"
#include "sys/sys_public.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The boot frame loop's host with no Fast3D in it: one window and one native renderer. It owns the platform window, its
 * events, display settings, lifecycle, capture and present (the Sys calls of sys_public.h), and it draws every graphics
 * task the game submits through the native submission queue, the native present and the native frame interpolation.
 *
 * A task is translated (R_Translate), its native items are drawn at once on the render target and kept for
 * interpolation when the picture glides. The surface the task drew (its physical colour image) is remembered, so the VI's
 * present by physical address shows the picture drawn for it, or the interpolated frame of that image at an alpha. A
 * picture read back is the last one drawn.
 *
 * The Sys calls come through one table so the unit tests run the module on a fake platform. R_HostGetSys is the
 * table of the real platform (r_host_sys.c). */
/* A platform event the window raised, handed on as the platform made it (an SDL event). */
typedef void (*R_HostEventHookFn)(void *context, const void *event);

/* The platform calls the host needs. The first group is required. The ops after render are optional: a platform without
 * one leaves it NULL and the host call for it returns false. */
typedef struct R_HostSys {
    bool (*init)(const Sys_Config *config);
    void (*shutdown)(void);
    bool (*poll_input)(Sys_Input *input);
    bool (*apply_display)(const Sys_DisplayRequest *request, float *applied_scale, char *error, size_t error_size);
    bool (*get_display_info)(Sys_DisplayInfo *info);
    bool (*get_topology)(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer,
                         size_t renderer_size, char *adapter, size_t adapter_size);
    bool (*set_present_mode)(Sys_PresentMode mode);
    bool (*set_msaa)(uint32_t samples);
    bool (*set_monitor)(uint32_t monitor);
    void (*set_lifecycle_hook)(Sys_LifecycleHook hook, void *context);
    void (*set_audio_device_hook)(Sys_AudioDeviceHook hook, void *context);
    uint64_t (*lifecycle_epoch)(void);
    bool (*present)(void);
    bool (*capture_to_memory)(unsigned char **rgb, uint32_t *width, uint32_t *height);
    void (*free_capture)(unsigned char *rgb);
    bool (*arm_capture)(void);
    bool (*read_armed_capture)(unsigned char **rgb, uint32_t *width, uint32_t *height);
    bool (*capture_file)(const char *path);
    bool (*render_target_size)(uint32_t *width, uint32_t *height);
    bool (*update_resources)(const R_Mesh *resources, size_t keep);
    bool (*render)(const R_CommandList *commands);
    /* Optional. */
    bool (*video_size)(uint32_t *width, uint32_t *height); /* the window's size in pixels */
    struct SDL_Window *(*window)(void);                    /* the platform window, NULL with none or headless */
    bool (*msaa_supported)(uint32_t samples);
    bool (*capture_pending)(void);
    bool (*set_brightness)(int percent);
    bool (*set_texture_filter)(int mode);
    bool (*set_world_smooth)(int on);
    bool (*set_window_mode)(int mode); /* 0 windowed, 1 borderless, 2 fullscreen */
    void (*set_event_hook)(R_HostEventHookFn hook, void *context);
} R_HostSys;

/* The real platform's table. */
const R_HostSys *R_HostGetSys(void);

typedef struct {
    const char *application_id; /* one ASCII path component */
    const char *window_title;
    int width, height;
    bool headless;
} R_HostConfig;

typedef struct R_Host R_Host;

/* NULL when the platform did not open or memory ran out. The table is copied. */
R_Host *R_HostOpen(const R_HostSys *sys, const R_HostConfig *config);
void R_HostClose(R_Host *host);

/* Window events. False when the window asked to close. The input of the poll is copied to input when it is not NULL. */
bool R_HostEvents(R_Host *host, Sys_Input *input);
bool R_HostPaused(const R_Host *host);
uint64_t R_HostLifecycleEpoch(const R_Host *host);
void R_HostQuit(R_Host *host);

/* Display. False with the reason in error, and the window as it was. */
bool R_HostDisplay(R_Host *host, const Sys_DisplayRequest *request, float *applied_scale, char *error,
                              size_t error_size);
bool R_HostInfo(R_Host *host, Sys_DisplayInfo *info);
bool R_HostTopology(R_Host *host, Sys_MonitorInfo *monitors, size_t capacity, size_t *count,
                               char *renderer, size_t renderer_size);
bool R_HostPresentMode(R_Host *host, Sys_PresentMode mode);
bool R_HostMsaa(R_Host *host, uint32_t samples);
bool R_HostMonitor(R_Host *host, uint32_t monitor);
void R_HostAudioHook(R_Host *host, Sys_AudioDeviceHook hook, void *context);
/* The size of the render target in pixels, 0 for both with no window. */
void R_HostTarget(R_Host *host, uint32_t *width, uint32_t *height);

/* Hooks the frame loop sets (the lifecycle hook runs on the window's thread and only records). */
typedef void (*R_HostLifecycleHookFn)(void *user, int paused);
void R_HostLifecycleHook(R_Host *host, R_HostLifecycleHookFn hook, void *user);

/* A tick's graphics tasks. group_begin before the tasks and group_end after (the result of R_FrameInterpGroupEnd:
 * 0 none ran, 1 ran, 3 kept for interpolation). */
void R_HostGroupBegin(R_Host *host);
int R_HostGroupEnd(R_Host *host);

/* Runs the task at dl in mem: translates it, draws its native items on the render target and hands it to the
 * interpolation. The colour image the task drew (the last G_SETCIMG that is not the depth image, as a physical address) is
 * found while the list is translated and is the surface the task is remembered by. Returns the commands translated, or 0
 * when the list could not be translated or the renderer refused the frame. stats may be NULL. No guest command is drawn:
 * those are counted in R_HostForeign. */
int R_HostRunTask(R_Host *host, const R_GuestMem *mem, uint32_t dl, R_TranslateStats *stats);
/* The colour image of the last task, 0 when it named none. */
uint32_t R_HostSurface(const R_Host *host);
/* What the last task drew (the runner's diagnostics). False before the first task. */
bool R_HostLast(const R_Host *host, R_PresentStats *stats);
/* Guest commands and draws the native renderer left undrawn, summed over the tasks run. */
size_t R_HostForeign(const R_Host *host);
size_t R_HostUnsupported(const R_Host *host);

/* Shows the picture drawn for the colour image at surface. False when no task drew it or the platform closed. */
bool R_HostPresent(R_Host *host, uint32_t surface);
/* True once quit was requested or a real presentation failed. False while merely waiting for the first drawn surface. */
bool R_HostClosed(const R_Host *host);

/* Frame interpolation of the image at surface (R_FrameInterpSelect, draw and present). The serial of the frame, or 0
 * when none is kept for the image. sequence nonzero keeps only a frame with a moving 3D camera. */
uint64_t R_HostInterpSelect(R_Host *host, uint32_t surface, int sequence);
bool R_HostInterpDraw(R_Host *host, float alpha);
/* The mouse turn of the next picture (R_FrameInterpSetLateLook): radians, yaw right and pitch up, read from the window
 * thread's newest mouse delta just before the draw. */
void R_HostInterpLateLook(R_Host *host, float yaw, float pitch);
bool R_HostInterpPresent(R_Host *host);
int R_HostInterpRead(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h);

/* The last picture drawn as w by h RGBA words with row 0 on top, scaled to the size asked. False when none was drawn. */
bool R_HostRead(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h);
/* The window picture without stalling the frame: arm before the frame, read after it. rgb is freed with
 * R_HostFreeCapture. */
bool R_HostCaptureArm(R_Host *host);
bool R_HostCaptureRead(R_Host *host, unsigned char **rgb, uint32_t *w, uint32_t *h);
void R_HostFreeCapture(R_Host *host, unsigned char *rgb);

/* The armed capture as w by h RGBA words (bytes red, green, blue, opaque), row 0 on top, scaled to the size asked. */
bool R_HostCaptureRgba(R_Host *host, uint32_t *rgba, uint32_t w, uint32_t h);
bool R_HostCapturePending(R_Host *host);
/* The last picture drawn to a file through the platform's capture. */
bool R_HostCaptureFile(R_Host *host, const char *path);

/* Sizes of the window and of the render target in pixels. False with no window. */
bool R_HostSizes(R_Host *host, uint32_t *window_w, uint32_t *window_h, uint32_t *render_w,
                            uint32_t *render_h);
/* The largest render target edge the device makes, 0 when unknown. */
bool R_HostMaxDimensions(R_Host *host, uint32_t *width, uint32_t *height);
bool R_HostMsaaSupported(R_Host *host, uint32_t samples);

/* Picture settings. False when the platform has no such call or refuses the value. */
bool R_HostBrightness(R_Host *host, int percent);
bool R_HostTextureFilter(R_Host *host, int mode);
bool R_HostWorldSmooth(R_Host *host, int on);
/* 0 windowed, 1 borderless, 2 fullscreen. */
bool R_HostWindowMode(R_Host *host, int mode);
/* Window events as the platform raised them, on its thread. NULL removes the hook. */
bool R_HostEventHook(R_Host *host, R_HostEventHookFn hook, void *context);
/* The platform window the game's input attaches to: NULL for a headless or offscreen run, a platform with no window op, or
 * no host. */
struct SDL_Window *R_HostWindow(R_Host *host);

/* The stop screen. The text goes to stderr and is set as the overlay text, which the game draws in its canonical font
 * (r_overlay_text.h), and the last picture drawn is shown again. No font is drawn here. */
void R_HostStopText(R_Host *host, const char *text);

#ifdef __cplusplus
}
#endif

#endif
