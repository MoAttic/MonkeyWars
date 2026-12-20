/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_HOST_H
#define N64C_NATIVE_HOST_H

#include "gfx/n64c_dl.h"
#include "native_interp.h"
#include "native_present.h"
#include "sys/sys_public.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The boot frame loop's host with no Fast3D in it: one window and one native renderer. It owns the platform window, its
 * events, display settings, lifecycle, capture and present (the Sys calls of sys_public.h), and it draws every graphics
 * task the game submits through the native extractor, the native present and the native frame interpolation.
 *
 * A task is translated (n64c_dl_translate), its native items are drawn at once on the render target and kept for
 * interpolation when the picture glides. The surface the task drew (its physical colour image) is remembered, so the VI's
 * present by physical address shows the picture drawn for it, or the interpolated frame of that image at an alpha. A
 * picture read back is the last one drawn.
 *
 * The Sys calls come through one table so the unit tests run the module on a fake platform. n64c_native_host_sys is the
 * table of the real platform (native_host_sys.c). */
/* A platform event the window raised, handed on as the platform made it (an SDL event). */
typedef void (*N64cHostEventHook)(void *context, const void *event);

/* The platform calls the host needs. The first group is required. The ops after render are optional: a platform without
 * one leaves it NULL and the host call for it returns false. */
typedef struct N64cHostSys {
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
    void (*set_event_hook)(N64cHostEventHook hook, void *context);
} N64cHostSys;

/* The real platform's table. */
const N64cHostSys *n64c_native_host_sys(void);

typedef struct {
    const char *application_id; /* one ASCII path component */
    const char *window_title;
    int width, height;
    bool headless;
} N64cNativeHostConfig;

typedef struct N64cNativeHost N64cNativeHost;

/* NULL when the platform did not open or memory ran out. The table is copied. */
N64cNativeHost *n64c_native_host_open(const N64cHostSys *sys, const N64cNativeHostConfig *config);
void n64c_native_host_close(N64cNativeHost *host);

/* Window events. False when the window asked to close. The input of the poll is copied to input when it is not NULL. */
bool n64c_native_host_events(N64cNativeHost *host, Sys_Input *input);
bool n64c_native_host_paused(const N64cNativeHost *host);
uint64_t n64c_native_host_lifecycle_epoch(const N64cNativeHost *host);
void n64c_native_host_quit(N64cNativeHost *host);

/* Display. False with the reason in error, and the window as it was. */
bool n64c_native_host_display(N64cNativeHost *host, const Sys_DisplayRequest *request, float *applied_scale, char *error,
                              size_t error_size);
bool n64c_native_host_info(N64cNativeHost *host, Sys_DisplayInfo *info);
bool n64c_native_host_topology(N64cNativeHost *host, Sys_MonitorInfo *monitors, size_t capacity, size_t *count,
                               char *renderer, size_t renderer_size);
bool n64c_native_host_present_mode(N64cNativeHost *host, Sys_PresentMode mode);
bool n64c_native_host_msaa(N64cNativeHost *host, uint32_t samples);
bool n64c_native_host_monitor(N64cNativeHost *host, uint32_t monitor);
void n64c_native_host_audio_hook(N64cNativeHost *host, Sys_AudioDeviceHook hook, void *context);
/* The size of the render target in pixels, 0 for both with no window. */
void n64c_native_host_target(N64cNativeHost *host, uint32_t *width, uint32_t *height);

/* Hooks the frame loop sets (the lifecycle hook runs on the window's thread and only records). */
typedef void (*N64cNativeHostLifecycleHook)(void *user, int paused);
void n64c_native_host_lifecycle_hook(N64cNativeHost *host, N64cNativeHostLifecycleHook hook, void *user);

/* A tick's graphics tasks. group_begin before the tasks and group_end after (the result of n64c_native_interp_group_end:
 * 0 none ran, 1 ran, 3 kept for interpolation). */
void n64c_native_host_group_begin(N64cNativeHost *host);
int n64c_native_host_group_end(N64cNativeHost *host);

/* Runs the task at dl in mem: translates it, draws its native items on the render target and hands it to the
 * interpolation. The colour image the task drew (the last G_SETCIMG that is not the depth image, as a physical address) is
 * found while the list is translated and is the surface the task is remembered by. Returns the commands translated, or 0
 * when the list could not be translated or the renderer refused the frame. stats may be NULL. No guest command is drawn:
 * those are counted in n64c_native_host_foreign. */
int n64c_native_host_run_task(N64cNativeHost *host, const N64cGfxMem *mem, uint32_t dl, N64cDlStats *stats);
/* The colour image of the last task, 0 when it named none. */
uint32_t n64c_native_host_surface(const N64cNativeHost *host);
/* What the last task drew (the runner's diagnostics). False before the first task. */
bool n64c_native_host_last(const N64cNativeHost *host, N64cPresentStats *stats);
/* Guest commands and draws the native renderer left undrawn, summed over the tasks run. */
size_t n64c_native_host_foreign(const N64cNativeHost *host);
size_t n64c_native_host_unsupported(const N64cNativeHost *host);

/* Shows the picture drawn for the colour image at surface. False when no task drew it or the platform closed. */
bool n64c_native_host_present(N64cNativeHost *host, uint32_t surface);
/* True once quit was requested or a real presentation failed. False while merely waiting for the first drawn surface. */
bool n64c_native_host_closed(const N64cNativeHost *host);

/* Frame interpolation of the image at surface (n64c_native_interp_select, draw and present). The serial of the frame, or 0
 * when none is kept for the image. sequence nonzero keeps only a frame with a moving 3D camera. */
uint64_t n64c_native_host_interp_select(N64cNativeHost *host, uint32_t surface, int sequence);
bool n64c_native_host_interp_draw(N64cNativeHost *host, float alpha);
/* The mouse turn of the next picture (n64c_native_interp_set_late_look): radians, yaw right and pitch up, read from the window
 * thread's newest mouse delta just before the draw. */
void n64c_native_host_interp_late_look(N64cNativeHost *host, float yaw, float pitch);
bool n64c_native_host_interp_present(N64cNativeHost *host);
int n64c_native_host_interp_read(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h);

/* The last picture drawn as w by h RGBA words with row 0 on top, scaled to the size asked. False when none was drawn. */
bool n64c_native_host_read(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h);
/* The window picture without stalling the frame: arm before the frame, read after it. rgb is freed with
 * n64c_native_host_free_capture. */
bool n64c_native_host_capture_arm(N64cNativeHost *host);
bool n64c_native_host_capture_read(N64cNativeHost *host, unsigned char **rgb, uint32_t *w, uint32_t *h);
void n64c_native_host_free_capture(N64cNativeHost *host, unsigned char *rgb);

/* The armed capture as w by h RGBA words (bytes red, green, blue, opaque), row 0 on top, scaled to the size asked. */
bool n64c_native_host_capture_rgba(N64cNativeHost *host, uint32_t *rgba, uint32_t w, uint32_t h);
bool n64c_native_host_capture_pending(N64cNativeHost *host);
/* The last picture drawn to a file through the platform's capture. */
bool n64c_native_host_capture_file(N64cNativeHost *host, const char *path);

/* Sizes of the window and of the render target in pixels. False with no window. */
bool n64c_native_host_sizes(N64cNativeHost *host, uint32_t *window_w, uint32_t *window_h, uint32_t *render_w,
                            uint32_t *render_h);
/* The largest render target edge the device makes, 0 when unknown. */
bool n64c_native_host_max_dimensions(N64cNativeHost *host, uint32_t *width, uint32_t *height);
bool n64c_native_host_msaa_supported(N64cNativeHost *host, uint32_t samples);

/* Picture settings. False when the platform has no such call or refuses the value. */
bool n64c_native_host_brightness(N64cNativeHost *host, int percent);
bool n64c_native_host_texture_filter(N64cNativeHost *host, int mode);
bool n64c_native_host_world_smooth(N64cNativeHost *host, int on);
/* 0 windowed, 1 borderless, 2 fullscreen. */
bool n64c_native_host_window_mode(N64cNativeHost *host, int mode);
/* Window events as the platform raised them, on its thread. NULL removes the hook. */
bool n64c_native_host_event_hook(N64cNativeHost *host, N64cHostEventHook hook, void *context);
/* The platform window the game's input attaches to: NULL for a headless or offscreen run, a platform with no window op, or
 * no host. */
struct SDL_Window *n64c_native_host_window(N64cNativeHost *host);

/* The stop screen. The text goes to stderr and is set as the overlay text, which the game draws in its canonical font
 * (native_overlay_text.h), and the last picture drawn is shown again. No font is drawn here. */
void n64c_native_host_stop_text(N64cNativeHost *host, const char *text);

#ifdef __cplusplus
}
#endif

#endif
