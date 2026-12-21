/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_HOST_H
#define R_HOST_H

#include "renderer/r_public.h"
#include "sys/sys_public.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The platform host of the native renderer: one window. It owns the platform window, its events, display settings,
 * lifecycle, capture and present (the Sys calls of sys_public.h). Frames are drawn by the plugin (r_plugin.h) through
 * the render and update_resources calls of the table. A picture read back is the last one presented.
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
    bool (*set_render_size)(uint32_t width, uint32_t height); /* fixes the render target size in pixels */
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

/* Shows the frame the platform drew last. False, and the host closed, when the platform could not present. */
bool R_HostPresent(R_Host *host);
/* True once quit was requested or a real presentation failed. */
bool R_HostClosed(const R_Host *host);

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

/* The stop screen. The text goes to stderr and the last picture drawn is shown again. No font is drawn here. */
void R_HostStopText(R_Host *host, const char *text);

#ifdef __cplusplus
}
#endif

#endif
