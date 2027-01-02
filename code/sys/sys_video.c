/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one video body over a Sys_GpuDevice.
 *
 * This file owns what every platform shares: the window, its cached size, the lifecycle and audio device events, the
 * render target size and scale, the MSAA and present mode settings, the frame loop around the device, the loading bar
 * frames, the display requests and the capture files. The GPU objects live in the device (sys_gpu_sdl.c on the desktop,
 * sys_gpu_gl.c for OpenGL ES), which Sys_GpuBackend gives. No platform is named here.
 */
#include "qcommon/com_format.h"
#include "qcommon/com_note.h"
#include "qcommon/com_screen.h"
#include "renderer/r_lights.h"
#include "renderer/r_present.h"
#include "renderer/r_public.h"
#include "renderer/r_text_shadow.h"
#include "sys_gpu.h"
#include "sys_local.h"
#include "sys_pipeline_states.h"
#include "sys_prewarm_budget.h"
#include "motech/gpu_prewarm.h"
#include "sys_boot_bar.h"
#include "sys_extract_paint.h"
#include "sys_video_policy.h"
#include <fenv.h>
#include <math.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#ifdef __GLIBC__
#include <malloc.h>
#endif

SDL_Window *sys_window;
/* What the video path is inside right now, for the hang report: a frame that never completes names its stage. */
static _Atomic(const char *) video_stage = "idle";
const char *Sys_VideoStage(void) { return atomic_load(&video_stage); }
void Sys_VideoStageSet(const char *stage) { atomic_store(&video_stage, stage); }

/* The device, and whether it holds a GPU (a window on the dummy video driver has none). */
static const Sys_GpuDevice *gpu;
static bool gpu_ready;
/* The largest target edge the open device makes, 0 when there is none. */
static uint32_t device_edge;
/* Render scale and MSAA. The render target is the window times the scale, or the fixed size. */
static uint32_t fixed_width, fixed_height;
static int render_aspect; /* a choice of Sys_SetRenderAspect */
static uint32_t msaa_samples = 1;
/* The target the device holds now, and the one size it could not make: a loop at 10000 frames a second neither retries
 * the allocation nor writes the same log line every frame. Asking for another scale, size or sample count forgets it. */
static bool target_valid;
static uint32_t target_width, target_height, target_msaa = 1;
static uint32_t failed_width, failed_height, failed_msaa;
static bool has_frame;
/* The texture set the device holds: how many textures, and whether one was set. */
static bool resources_ready;
static size_t resources_count;
static R_RenderStats headless_stats;
static bool headless_has_stats;
static Sys_PresentMode present_mode = SYS_PRESENT_VSYNC;
static Sys_LifecycleHook lifecycle_hook;
static void *lifecycle_context;
static uint64_t lifecycle_epoch;
static SDL_AtomicInt window_paused;
static SDL_AtomicInt cached_window_w;
static SDL_AtomicInt cached_window_h;
/* The prewarm asks for the swapchain image without waiting for it: a window that is not shown yet may never give one, and
 * a wait would hold the whole start. A frame that got none is skipped and says so here, and the prewarm tries again. */
static bool prewarm_no_wait;
static Sys_StartupTaskFn startup_task_fn;
static void *startup_task_ctx;
static bool startup_ended;
/* The steps of the start and its ROM. With none set the whole bar is the shader prewarm. */
static const SysBootPlan whole_bar_prewarm = {.end = {[SYS_BOOT_STAGE_SHADERS] = 1.0f}};
static SysBootPlan boot_plan = {.end = {[SYS_BOOT_STAGE_SHADERS] = 1.0f}};
/* The opening extraction screen of a start with files in its inbox, which the prewarm draws in place of the bar. */
static MoTechExtractScreen *boot_extract;
static const SysBootFont *boot_extract_font;
/* The part of the screen's bar that the reading of the ROM fills; the shader prewarm fills the rest. */
static constexpr float EXTRACT_PREWARM_FROM = SYS_EXTRACT_PREWARM_FROM;
static bool hold_windowed;

void Sys_VideoSetStartupTask(Sys_StartupTaskFn fn, void *ctx) {
    startup_task_fn = fn;
    startup_task_ctx = ctx;
    if (fn)
        startup_ended = false;
}

bool Sys_VideoStartupEnded(void) { return startup_ended; }

void Sys_VideoSetBootSteps(const SysBootPlan *plan) {
    boot_plan = plan ? *plan : whole_bar_prewarm;
}

void Sys_VideoSetBootExtract(MoTechExtractScreen *screen, const SysBootFont *font) {
    boot_extract = screen;
    boot_extract_font = font;
}

void Sys_VideoHoldWindowed(void) { hold_windowed = true; }
static bool frame_skipped;
static char last_error[512];
/* The need of the device that did not open in the last start, NULL when the start did not fail there. */
static const char *gpu_need;
static Sys_AudioDeviceHook audio_device_hook;
static void *audio_device_context;

/**
 * Records a failed video step: logs it with the SDL error, keeps it for Sys_GetLastError and answers false.
 *
 * @param stage The step that failed.
 * @return Always false, so a caller can return it.
 */
bool Sys_VideoFail(const char *stage) {
    char message[512];
    const char *detail = SDL_GetError();
    Com_Text(message, sizeof(message), "video: %s: %s", stage, detail && *detail ? detail : "no SDL error detail");
    Sys_Warn(message);
    Com_Text(last_error, sizeof(last_error), "%s", message);
    return false;
}

/**
 * Tells whether the loading bar frames are drawing.
 *
 * @return True during the prewarm.
 */
bool Sys_VideoPrewarming(void) { return prewarm_no_wait; }

/**
 * Tells the shared body this draw or present took nothing and shows no new frame.
 */
void Sys_VideoFrameSkipped(void) { frame_skipped = true; }

void Sys_KeepError(const char *message) { Com_Text(last_error, sizeof(last_error), "%s", message); }

void Sys_ForgetStartFailure(void) {
    last_error[0] = '\0';
    gpu_need = nullptr;
}

const char *Sys_GpuNeed(void) { return gpu_need; }

void Sys_GetLastError(char *buffer, size_t size) {
    if (!buffer || !size)
        return;
    Com_Text(buffer, size, "%s", last_error);
    last_error[0] = '\0';
}

void Sys_SetAudioDeviceHook(Sys_AudioDeviceHook hook, void *context) {
    audio_device_hook = hook;
    audio_device_context = context;
}

/**
 * Raises a lifecycle event to the hook with the next epoch.
 *
 * @param event The event.
 */
static void lifecycle_fire(Sys_LifecycleEvent event) {
    ++lifecycle_epoch;
    if (lifecycle_hook)
        lifecycle_hook(lifecycle_context, event, lifecycle_epoch);
}

/**
 * Reads the size of the window in pixels. The window must exist.
 *
 * @param width Receives the width.
 * @param height Receives the height.
 * @return True when the window gives a size with pixels in it.
 */
static bool window_pixel_size(int *width, int *height) {
    return SDL_GetWindowSizeInPixels(sys_window, width, height) && *width > 0 && *height > 0;
}

/**
 * Tells whether a GPU device is open on a window.
 *
 * @return False for a headless run, a run with no GPU and a run with no window.
 */
static bool window_gpu_ready(void) { return !sys_headless && gpu_ready && sys_window; }

/**
 * Keeps the window's pixel size where the render thread can read it without touching SDL's window.
 *
 * @param fallback_w The width to keep when the window gives none.
 * @param fallback_h The height to keep when the window gives none.
 */
static void cache_window_size(int fallback_w, int fallback_h) {
    int w = fallback_w;
    int h = fallback_h;
    if (sys_window) {
        int pw = 0;
        int ph = 0;
        if (window_pixel_size(&pw, &ph)) {
            w = pw;
            h = ph;
        }
    }
    if (w > 0 && h > 0) {
        SDL_SetAtomicInt(&cached_window_w, w);
        SDL_SetAtomicInt(&cached_window_h, h);
    }
}

/**
 * Hands an added, removed or changed playback device to the audio hook.
 *
 * @param event An audio device event.
 */
static void audio_device_changed(const SDL_Event *event) {
    if (!audio_device_hook || event->adevice.recording)
        return;
    Sys_AudioDeviceEvent kind = SYS_AUDIO_DEVICE_CHANGED;
    if (event->type == SDL_EVENT_AUDIO_DEVICE_ADDED)
        kind = SYS_AUDIO_DEVICE_ADDED;
    else if (event->type == SDL_EVENT_AUDIO_DEVICE_REMOVED)
        kind = SYS_AUDIO_DEVICE_REMOVED;
    audio_device_hook(audio_device_context, kind, (uint32_t)event->adevice.which);
}

/**
 * Watches the window events the input poll does not hand on: minimized and restored windows, audio devices, and the
 * mobile suspend and resume. It runs on whatever thread SDL raises the event on, so it only sets flags and calls hooks.
 *
 * @param userdata Unused.
 * @param event The event.
 * @return True always, so the event goes on to the queue.
 */
static bool SDLCALL video_event_watch(void *userdata, SDL_Event *event) {
    (void)userdata;
    switch (event->type) {
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (event->window.data1 > 0 && event->window.data2 > 0) {
            SDL_SetAtomicInt(&cached_window_w, event->window.data1);
            SDL_SetAtomicInt(&cached_window_h, event->window.data2);
        }
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        SDL_SetAtomicInt(&window_paused, 1);
        break;
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        SDL_SetAtomicInt(&window_paused, 0);
        break;
    case SDL_EVENT_AUDIO_DEVICE_ADDED:
    case SDL_EVENT_AUDIO_DEVICE_REMOVED:
    case SDL_EVENT_AUDIO_DEVICE_FORMAT_CHANGED:
        audio_device_changed(event);
        break;
    case SDL_EVENT_WILL_ENTER_BACKGROUND:
        SDL_SetAtomicInt(&window_paused, 1);
        lifecycle_fire(SYS_LIFECYCLE_SUSPEND);
        break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
        SDL_SetAtomicInt(&window_paused, 0);
        lifecycle_fire(SYS_LIFECYCLE_RESUME);
        break;
    default:
        break;
    }
    return true;
}

/* Cuts a window request to what the windowing layer and the device take, keeping its aspect. */
static void window_within(int *width, int *height) {
    const uint32_t edge = device_edge && device_edge < SYS_WINDOW_EDGE_MAX ? device_edge : SYS_WINDOW_EDGE_MAX;
    MoTechViewportSize cut;
    if (*width > 0 && *height > 0 &&
        motech_viewport_clamp((MoTechViewportSize){(uint32_t)*width, (uint32_t)*height}, Sys_TargetLimit(edge), &cut) ==
            MOTECH_OK) {
        *width = (int)cut.width;
        *height = (int)cut.height;
    }
}

/**
 * Gives the render target size for a swapchain of width by height: the fixed size when one is set, else the size of the
 * window cut to the shape asked for. A size past the device limit is cut to it with its aspect kept.
 *
 * @param width The window width in pixels.
 * @param height The window height in pixels.
 * @param out_w Receives the target width.
 * @param out_h Receives the target height.
 * @return True when the size fits.
 */
static bool render_size_for(uint32_t width, uint32_t height, uint32_t *out_w, uint32_t *out_h) {
    if (fixed_width && fixed_height) {
        *out_w = fixed_width;
        *out_h = fixed_height;
        return true;
    }
    MoTechViewportSize cut;
    if (!Sys_AspectCut(render_aspect, &width, &height) ||
        motech_viewport_clamp((MoTechViewportSize){width, height}, Sys_TargetLimit(device_edge), &cut) != MOTECH_OK)
        return false;
    *out_w = cut.width;
    *out_h = cut.height;
    return true;
}

/**
 * Makes the device's targets for a size when they are not those already, and remembers a size the device refused.
 *
 * @param width The target width.
 * @param height The target height.
 * @return True when the device holds a target of that size and the current sample count.
 */
static bool ensure_target(uint32_t width, uint32_t height) {
    const bool held_size = width == target_width && height == target_height;
    if (target_valid && held_size && target_msaa == msaa_samples)
        return true;
    const bool refused_size = width == failed_width && height == failed_height;
    if (failed_width && refused_size && msaa_samples == failed_msaa)
        return false;
    if (!gpu_ready)
        return false;
    if (!gpu->target(width, height, msaa_samples)) {
        target_valid = false;
        failed_width = width;
        failed_height = height;
        failed_msaa = msaa_samples;
        return false;
    }
    target_valid = true;
    target_width = width;
    target_height = height;
    target_msaa = msaa_samples;
    has_frame = false;
    return true;
}

bool Sys_SetRenderResources(const R_Mesh *mesh) { return Sys_UpdateRenderResources(mesh, 0); }

/* Replaces the texture set with mesh's textures. The first keep textures are the ones the current set already holds, in
 * the same order and unchanged, so only the textures after them upload. A registry that only grows then costs the new
 * textures, not the whole table. */
bool Sys_UpdateRenderResources(const R_Mesh *mesh, size_t keep) {
    if (!R_ValidateMesh(mesh)) {
        Sys_Warn("video: invalid mesh resources");
        return false;
    }
    if (!sys_headless) {
        if (!gpu_ready)
            return Sys_VideoFail("set render resources before GPU initialization");
        const bool past_set = keep > mesh->texture_count || keep > resources_count;
        const bool none_held = keep && !resources_ready;
        if (past_set || none_held) {
            Sys_Warn("video: kept textures are not in the current set");
            return false;
        }
        if (!gpu->upload(mesh, keep))
            return false;
    }
    resources_count = mesh->texture_count;
    resources_ready = true;
    return true;
}

/**
 * Says whether every pass that has textures finds the set the device holds.
 *
 * @param passes The passes.
 * @param pass_count Their count.
 * @return True when every textured pass matches the set.
 */
static bool pass_resources_ok(const R_Pass *passes, size_t pass_count) {
    for (size_t p = 0; p < pass_count; ++p) {
        if (!passes[p].has_mesh || passes[p].mesh.texture_count == 0)
            continue;
        if (!resources_ready || !passes[p].mesh.textures || passes[p].mesh.texture_count != resources_count)
            return false;
    }
    return true;
}

bool Sys_SetFullscreen(bool fullscreen) {
    if (sys_headless)
        return true;
    return sys_window && SDL_SetWindowFullscreen(sys_window, fullscreen);
}

/**
 * The aspect of the video surface.
 *
 * @return Width over height of the window, or of the render target when there is no window, or 0.0f when neither has
 *         a size yet. A caller treats 0.0f as no video.
 */
float Sys_VideoAspect(void) {
    int width = 0;
    int height = 0;
    if (!sys_headless && sys_window && window_pixel_size(&width, &height)) {
        Com_ScreenUpright(&width, &height);
        return (float)width / (float)height;
    }
    return target_height ? (float)target_width / (float)target_height : 0.0f;
}

bool Sys_GetRenderStats(R_RenderStats *stats) {
    if (!stats)
        return false;
    if (sys_headless || !gpu_ready) {
        if (!headless_has_stats)
            return false;
        *stats = headless_stats;
        return true;
    }
    return gpu->stats(stats);
}

/**
 * Draws one command list: validates it, sizes the target from the window and hands the frame to the device. A headless
 * run only counts the frame.
 *
 * @param commands The frame.
 * @return True when the frame was drawn, or skipped for the loading bar.
 */
static bool render_masked(const R_CommandList *commands) {
    const uint64_t start_ns = Sys_Nanoseconds();
    frame_skipped = false;
    if (!R_Validate(commands)) {
        Sys_Warn("video: invalid render command list");
        return false;
    }
    if (!pass_resources_ok(commands->passes, commands->pass_count)) {
        Sys_Warn("video: mesh texture resources were not loaded");
        return false;
    }
    if (sys_headless) {
        R_ComputeStats(commands, &headless_stats);
        const uint64_t end_ns = Sys_Nanoseconds();
        headless_stats.frame_us = end_ns >= start_ns ? (end_ns - start_ns) / 1000u : 0u;
        headless_has_stats = true;
        return true;
    }
    if (!gpu_ready)
        return Sys_VideoFail("render without GPU device");
    uint32_t width = 0;
    uint32_t height = 0;
    {
        int w = SDL_GetAtomicInt(&cached_window_w);
        int h = SDL_GetAtomicInt(&cached_window_h);
        Com_ScreenUpright(&w, &h);
        if (w < 1 || h < 1)
            return Sys_VideoFail("get window size for the render target");
        width = (uint32_t)w;
        height = (uint32_t)h;
    }
    const uint32_t swap_width = width, swap_height = height;
    if (!render_size_for(swap_width, swap_height, &width, &height))
        return Sys_VideoFail("render size from scale");
    Sys_VideoStageSet("prepare render targets");
    if (!ensure_target(width, height))
        return Sys_VideoFail("prepare render targets");
    if (!gpu->draw(commands))
        return false;
    if (!frame_skipped)
        has_frame = true;
    return true;
}

bool Sys_CaptureFrameToMemory(unsigned char **rgb, uint32_t *width, uint32_t *height) {
    const bool no_frame = sys_headless || !gpu_ready || !has_frame;
    const bool no_out = !rgb || !width || !height;
    if (no_frame || no_out)
        return false;
    return gpu->read_pixels(rgb, width, height);
}

void Sys_FreeCapture(unsigned char *rgb) { SDL_free(rgb); }

bool Sys_CaptureFrame(const char *path) {
    if (!path || !*path)
        return false;
    unsigned char *rgb = NULL;
    uint32_t width = 0, height = 0;
    if (!Sys_CaptureFrameToMemory(&rgb, &width, &height))
        return false;
    FILE *out = fopen(path, "wb");
    bool ok = out && fprintf(out, "P6\n%u %u\n255\n", width, height) >= 0 &&
              fwrite(rgb, 3, (size_t)width * height, out) == (size_t)width * height;
    if (out && fclose(out) != 0)
        ok = false;
    SDL_free(rgb);
    return ok;
}

/* Only a window the device presents to has a mode to choose: an offscreen target has no swapchain. */
bool Sys_PresentModeSupported(Sys_PresentMode mode) {
    if (mode > SYS_PRESENT_IMMEDIATE || !window_gpu_ready())
        return false;
    return gpu->present_supported(mode);
}

/* The mode takes at the next present. Vsync is what the window starts with. */
bool Sys_SetPresentMode(Sys_PresentMode mode) {
    if (!Sys_PresentModeSupported(mode))
        return false;
    present_mode = mode;
    return true;
}

Sys_PresentMode Sys_GetPresentMode(void) { return present_mode; }

bool Sys_VideoSize(uint32_t *width, uint32_t *height) {
    int w = 0, h = 0;
    const bool no_out = !width || !height;
    if (sys_headless || !sys_window || no_out)
        return false;
    if (!window_pixel_size(&w, &h))
        return false;
    Com_ScreenUpright(&w, &h);
    *width = (uint32_t)w;
    *height = (uint32_t)h;
    return true;
}

SDL_Window *Sys_Window(void) { return sys_headless ? NULL : sys_window; }

bool Sys_SetWindowSize(uint32_t width, uint32_t height) {
    const bool no_window = sys_headless || !sys_window;
    const bool empty = !width || !height;
    const bool huge = width > INT32_MAX || height > INT32_MAX;
    if (no_window || empty || huge)
        return false;
    int w = (int)width, h = (int)height;
    window_within(&w, &h);
    const bool ok = SDL_SetWindowSize(sys_window, w, h) && SDL_SyncWindow(sys_window);
    if (ok)
        cache_window_size(w, h);
    return ok;
}

bool Sys_RenderTargetSize(uint32_t *width, uint32_t *height) {
    uint32_t w = 0, h = 0;
    if (!width || !height || !Sys_VideoSize(&w, &h))
        return false;
    return render_size_for(w, h, width, height);
}

bool Sys_SetRenderSize(uint32_t width, uint32_t height) {
    if ((width == 0) != (height == 0))
        return false;
    if ((uint64_t)width * height > UINT64_MAX / 16u)
        return false;
    if (width) {
        MoTechViewportSize cut;
        if (motech_viewport_clamp((MoTechViewportSize){width, height}, Sys_TargetLimit(device_edge), &cut) != MOTECH_OK)
            return false;
        width = cut.width;
        height = cut.height;
    }
    fixed_width = width;
    fixed_height = height;
    failed_width = 0;
    return true;
}

bool Sys_SetRenderAspect(int choice) {
    if (choice < 0 || choice >= SYS_ASPECT_CHOICES)
        return false;
    render_aspect = choice;
    failed_width = 0;
    return true;
}

bool Sys_MsaaSupported(uint32_t samples) {
    if (samples == 1)
        return true;
    if (samples != 2 && samples != 4 && samples != 8)
        return false;
    if (sys_headless || !gpu_ready)
        return false;
    return gpu->msaa_supported(samples);
}
bool Sys_DynamicLightsSupported(void) { return sys_headless || !gpu_ready || gpu->draws_lights(); }
bool Sys_ShowFiltersSupported(void) { return sys_headless || !gpu_ready || gpu->shows_filters(); }
bool Sys_SetMsaa(uint32_t samples) {
    if (!Sys_MsaaSupported(samples))
        return false;
    msaa_samples = samples;
    failed_width = 0;
    return true;
}
uint32_t Sys_GetMsaa(void) { return msaa_samples; }

/**
 * Makes the render target now with the current scale and sample count, so a target the device refuses fails here and
 * not in the next frame.
 *
 * @param error Receives the refusal.
 * @param size Size of the error buffer.
 * @return True when the device holds the target, or has no GPU to make one on.
 */
bool Sys_VideoTargetNow(char *error, size_t size) {
    if (sys_headless || !gpu_ready)
        return true;
    uint32_t width = 0, height = 0;
    if (!Sys_RenderTargetSize(&width, &height)) {
        Com_Text(error, size, "the window has no size to make a render target for");
        return false;
    }
    if (ensure_target(width, height))
        return true;
    Com_Text(error, size, "the device cannot make a %ux%u render target with %u samples", width, height,
             msaa_samples);
    return false;
}

/* The API choice the device was made with, which r_renderer and r_adapter ask for. */
static char backend_renderer[16] = "auto";
static char backend_adapter[SYS_BACKEND_NAME] = "auto";

/**
 * Tests whether text holds a word, ignoring case.
 *
 * @param text The text to search.
 * @param word The word.
 * @return True when the word is in the text.
 */
static bool text_has(const char *text, const char *word) {
    const size_t length = strlen(word);
    for (; *text; ++text)
        if (!strncasecmp(text, word, length))
            return true;
    return false;
}

/**
 * Forgets what the old device held, since the new one starts empty: its targets, texture set, swap mode and frame.
 */
static void device_state_reset(void) {
    target_valid = false;
    target_width = target_height = 0;
    target_msaa = 1;
    failed_width = 0;
    has_frame = false;
    resources_ready = false;
    resources_count = 0;
    present_mode = SYS_PRESENT_VSYNC;
}

/**
 * Opens the device with the choice made and checks the choice against what opened.
 *
 * @param renderer The renderer choice.
 * @param adapter The adapter choice.
 * @param error Receives the refusal.
 * @param size Size of the error buffer.
 * @return True when the device opened and is what was asked for.
 */
static bool backend_open(const char *renderer, const char *adapter, char *error, size_t size) {
    char cause[256] = "";
    if (!gpu->open(sys_window, false, cause, sizeof cause)) {
        if (!cause[0])
            Sys_GetLastError(cause, sizeof cause);
        Com_Text(error, size, "the %s device did not open: %s", renderer, cause[0] ? cause : "no reason given");
        return false;
    }
    Sys_GpuInfo info = {0};
    (void)gpu->info(&info);
    if (!strcmp(renderer, "software") && !info.software) {
        Com_Text(error, size, "the opened %s device does not report a software rasterizer",
                 info.renderer[0] ? info.renderer : "GPU");
        return false;
    }
    if (strcmp(adapter, "auto") != 0 && !text_has(info.adapter, adapter)) {
        if (info.adapter[0])
            Com_Text(error, size, "the opened device is %s, not %s", info.adapter, adapter);
        else
            Com_Text(error, size, "the opened device names no adapter, so %s cannot be matched", adapter);
        return false;
    }
    return true;
}

/**
 * Swaps the GPU backend on the existing window. The GPU drains, the old device closes, the new one opens on the same
 * window. A refusal closes what opened, opens the old device again and says why. The new device starts without targets
 * or textures, so the caller marks the texture table dirty and applies the display, presentation and graphics again.
 *
 * @param renderer auto, opengl, vulkan or software.
 * @param adapter auto or a name the opened device reports.
 * @param error Receives the exact refusal.
 * @param size Size of the error buffer.
 * @return True when the new backend is in force, or already was.
 */
bool Sys_VideoSwapBackend(const char *renderer, const char *adapter, char *error, size_t size) {
    const bool no_name = !renderer || !adapter;
    if (no_name || !error || !size)
        return false;
    error[0] = '\0';
    if (!strcmp(renderer, backend_renderer) && !strcmp(adapter, backend_adapter))
        return true;
    if (!window_gpu_ready()) {
        Com_Text(error, size, "no GPU device is open on this window");
        return false;
    }
    if (strlen(renderer) >= sizeof backend_renderer || strlen(adapter) >= sizeof backend_adapter) {
        Com_Text(error, size, "the renderer or adapter name is too long");
        return false;
    }
    if (!gpu->select(renderer, adapter, error, size)) {
        char restore[256];
        (void)gpu->select(backend_renderer, backend_adapter, restore, sizeof restore);
        return false;
    }
    gpu->wait_idle();
    gpu->close();
    device_state_reset();
    if (backend_open(renderer, adapter, error, size)) {
        Com_Text(backend_renderer, sizeof backend_renderer, "%s", renderer);
        Com_Text(backend_adapter, sizeof backend_adapter, "%s", adapter);
        Com_Note("video: backend swapped on the open window");
        return true;
    }
    /* Refused: put the old device back so the window keeps drawing, and report the refusal that was met. */
    gpu->close();
    device_state_reset();
    char again[256] = "";
    if (!gpu->select(backend_renderer, backend_adapter, again, sizeof again) ||
        !backend_open(backend_renderer, backend_adapter, again, sizeof again)) {
        gpu_ready = false;
        char met[256];
        Com_Text(met, sizeof met, "%s", error);
        Com_Text(error, size, "%s, and the previous backend did not open again: %s", met, again);
    }
    return false;
}

bool Sys_SetFramesInFlight(uint32_t frames) {
    if (sys_headless || !gpu_ready)
        return false;
    return gpu->frames_in_flight(frames);
}

#if defined(__linux__)
/**
 * Closes a file that was only read. A refusal loses nothing that was read, so it is logged and the value stands.
 *
 * @param file The file, or NULL for one that did not open.
 */
static void close_read_file(FILE *file) {
    if (file && fclose(file) != 0)
        Sys_Warn("video: a system file did not close");
}

/**
 * Reads the number that follows a key at the start of a line.
 *
 * @param line The line.
 * @param key The text the line must start with, empty for none.
 * @param value Receives the number, untouched when the line does not hold one.
 * @return True when a number was read.
 */
static bool line_number(const char *line, const char *key, uint64_t *value) {
    const size_t length = strlen(key);
    if (strncmp(line, key, length) != 0)
        return false;
    char *end = nullptr;
    const unsigned long long parsed = strtoull(line + length, &end, 10);
    if (end == line + length)
        return false;
    *value = parsed;
    return true;
}

/**
 * Gives the memory of this process now, in bytes. The status file counts in KiB, whatever the page size of the kernel.
 *
 * @return The resident bytes, or 0 when the system does not say.
 */
static uint64_t process_rss_bytes(void) {
    FILE *status = fopen("/proc/self/status", "r");
    char line[256];
    uint64_t kib = 0;
    while (status && fgets(line, sizeof line, status))
        if (line_number(line, "VmRSS:", &kib))
            break;
    close_read_file(status);
    return kib * 1024u;
}

/**
 * Reads the number in a cgroup limit file.
 *
 * @param path The file.
 * @return The number, 0 for max or a file that is not there.
 */
static uint64_t cgroup_limit_file(const char *path) {
    FILE *file = fopen(path, "r");
    char line[64];
    uint64_t value = 0;
    if (file && fgets(line, sizeof line, file))
        (void)line_number(line, "", &value);
    close_read_file(file);
    return value;
}
#else
/**
 * Gives the memory of this process now. No memory limit is known on this system, so the prewarm never compares it.
 *
 * @return 0, the system does not say.
 */
static uint64_t process_rss_bytes(void) {
    return 0;
}
#endif

/**
 * Gives the most memory this process may use: the smaller of the machine's memory and the limit of its cgroup or any
 * cgroup above it (a container or a service).
 *
 * @return The limit in bytes, or 0 when the system does not say.
 */
static uint64_t process_memory_limit_bytes(void) {
#if defined(__linux__)
    /* MemAvailable is the room the system (or the container's own meminfo) can still give, which MemTotal is not: a
     * container already holds part of its total. MemTotal bounds only a system that does not report MemAvailable. */
    uint64_t limit = 0, available = 0;
    FILE *info = fopen("/proc/meminfo", "r");
    char line[480];
    while (info && fgets(line, sizeof line, info)) {
        uint64_t kib = 0;
        if (line_number(line, "MemAvailable:", &kib))
            available = kib * 1024u;
        else if (line_number(line, "MemTotal:", &kib))
            limit = kib * 1024u;
    }
    close_read_file(info);
    if (available)
        limit = 0;
    char path[512] = "";
    FILE *self = fopen("/proc/self/cgroup", "r");
    if (self) {
        while (fgets(line, sizeof line, self))
            if (!strncmp(line, "0::", 3)) {
                char *newline = strchr(line, '\n');
                if (newline)
                    *newline = '\0';
                Com_Text(path, sizeof path, "%s", line + 3);
            }
        close_read_file(self);
    }
    for (;;) {
        char file[600];
        Com_Text(file, sizeof file, "/sys/fs/cgroup%s/memory.max", strcmp(path, "/") ? path : "");
        limit = sys_prewarm_tighter(limit, cgroup_limit_file(file));
        char *slash = strrchr(path, '/');
        if (!slash || slash == path)
            break;
        *slash = 0;
    }
    return sys_prewarm_limit(available, process_rss_bytes(), limit);
#else
    return 0;
#endif
}

bool Sys_MemoryHolds(uint64_t bytes) {
    const uint64_t now = process_rss_bytes();
    return sys_prewarm_may_extend(process_memory_limit_bytes(), now, now + bytes);
}

/**
 * Builds one flat rectangle of the bar, in pixels of a w by h target, as a quad whose top edge is colour `top` and foot
 * colour `foot`. Clip space is y up, so the pixel rows are flipped.
 *
 * @param out Receives the four vertices.
 * @param rect The rectangle in pixels from the top left.
 * @param w Target width.
 * @param h Target height.
 * @param top The colour of the top edge.
 * @param foot The colour of the foot.
 */
static void prewarm_quad(R_Vertex out[4], SysBarRect rect, uint32_t w, uint32_t h, const float top[4],
                         const float foot[4]) {
    const float x0 = 2.0f * (float)rect.x / (float)w - 1.0f;
    const float x1 = 2.0f * (float)((int64_t)rect.x + rect.width) / (float)w - 1.0f;
    const float y0 = 1.0f - 2.0f * (float)rect.y / (float)h;
    const float y1 = 1.0f - 2.0f * (float)((int64_t)rect.y + rect.height) / (float)h;
    const float xs[4] = {x0, x1, x1, x0};
    const float ys[4] = {y0, y0, y1, y1};
    for (int i = 0; i < 4; ++i) {
        out[i] = (R_Vertex){.position = {xs[i], ys[i], 0.5f}};
        memcpy(out[i].color, i < 2 ? top : foot, 4 * sizeof(float));
    }
}

static const SysBootFont *boot_font;
static const SysBootFont *boot_font_uploaded;
static R_Texture boot_texture;
/* The atlas, the wordmark and the check mark of the extraction screen that the device holds. */
static const uint8_t *extract_uploaded_font;
static uint32_t extract_uploaded_wide, extract_uploaded_check;

void Sys_VideoSetBootFont(const SysBootFont *font) {
    boot_font = font;
}

/**
 * Puts the atlas of the boot font on the device, once for each font bound. A start with no font draws the bar without text.
 *
 * @return False when the device refused the atlas.
 */
static bool boot_font_upload(void) {
    if (!boot_font || boot_font_uploaded == boot_font)
        return true;
    static R_Vertex triangle[3];
    static const uint32_t triangle_indices[3] = {0, 1, 2};
    static const R_Material material = {.texture_index = 0, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP,
                                        .filter = R_FILTER_LINEAR, .alpha_mode = R_ALPHA_BLEND};
    static const R_Batch batch = {.first_index = 0, .index_count = 3, .material_index = 0, .draw_state_index = 0};
    boot_texture = (R_Texture){.width = boot_font->width, .height = boot_font->height, .rgba8 = boot_font->rgba};
    const R_Mesh resources = {.vertices = triangle, .vertex_count = 3, .indices = triangle_indices, .index_count = 3,
                              .textures = &boot_texture, .texture_count = 1, .materials = &material, .material_count = 1,
                              .batches = &batch, .batch_count = 1};
    if (!Sys_SetRenderResources(&resources))
        return false;
    boot_font_uploaded = boot_font;
    extract_uploaded_font = nullptr; /* the device holds the bar's atlas now */
    return true;
}

/**
 * Lays out one frame of the loading screen on a w by h target with the bound font. With no font the frame is the bar alone.
 *
 * @param scene Receives the frame.
 * @param log The lines and the fill.
 * @return False when the font cannot set a line.
 */
static bool boot_scene(SysBootScene *scene, uint32_t w, uint32_t h, const SysBootLog *log) {
    if (boot_font) {
        if (sys_boot_scene(boot_font, w, h, log, scene))
            return true;
        return Sys_VideoFail("set the loading text");
    }
    *scene = (SysBootScene){0};
    scene->bar = sys_progress_bar(sys_progress_boot_track(w, h), log->fraction);
    return true;
}

/** One flat quad of the boot bar, drawn with no depth. */
static bool boot_submit_quad(R_CommandList *commands, const R_Vertex quad[4]) {
    static const uint32_t quad_indices[6] = {0, 1, 2, 0, 2, 3};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE};
    static const R_Batch batch = {.first_index = 0, .index_count = 6, .material_index = 0, .draw_state_index = 0};
    /* The pass keeps pointers to its draw state until the list is drawn, so the state outlives this call. */
    static R_DrawState flat;
    flat = R_DrawStateFromMaterial(&material);
    flat.depth_test = false;
    flat.depth_write = false;
    R_Pass pass;
    R_PassInit(&pass);
    pass.mesh = (R_Mesh){.vertices = quad, .vertex_count = 4, .indices = quad_indices, .index_count = 6,
                         .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
    pass.has_mesh = true;
    pass.draw_states = &flat;
    pass.draw_state_count = 1;
    return R_SubmitPass(commands, &pass);
}

/** The quad of one glyph in clip space, moved by (dx, dy) pixels, in one colour. */
static void boot_glyph_quad(R_Vertex out[4], const SysBootGlyph *glyph, float dx, float dy, uint32_t w, uint32_t h,
                            const float color[4]) {
    const float x0 = 2.0f * (glyph->x + dx) / (float)w - 1.0f, x1 = 2.0f * (glyph->x + glyph->w + dx) / (float)w - 1.0f;
    const float y0 = 1.0f - 2.0f * (glyph->y + dy) / (float)h, y1 = 1.0f - 2.0f * (glyph->y + glyph->h + dy) / (float)h;
    const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y0, y0, y1, y1};
    const float us[4] = {glyph->u0, glyph->u1, glyph->u1, glyph->u0}, vs[4] = {glyph->v0, glyph->v0, glyph->v1, glyph->v1};
    for (int i = 0; i < 4; ++i) {
        out[i] = (R_Vertex){.position = {xs[i], ys[i], 0.5f}, .uv = {us[i], vs[i]}};
        memcpy(out[i].color, color, 4 * sizeof(float));
    }
}

/**
 * Draws a line of the boot font: the dark drop shadow of the frame, then the glyphs in their colour. `slot` names the
 * buffers the frame keeps until it is drawn, one for each line of a frame.
 */
static bool boot_submit_text(R_CommandList *commands, const SysBootText *text, const uint8_t rgb[3], unsigned slot,
                             uint32_t w, uint32_t h) {
    enum { kGlyphs = 2 * SYS_BOOT_TEXT_MAX, kSlots = 2 * SYS_BOOT_LOG_LINES + 2 };
    static R_Vertex vertices[kSlots][kGlyphs * 4];
    static uint32_t indices[kGlyphs * 6];
    static R_Batch batches[kSlots];
    static const R_Material material = {.texture_index = 0, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP,
                                        .filter = R_FILTER_LINEAR, .alpha_mode = R_ALPHA_BLEND};
    if (!boot_font || text->count == 0)
        return true;
    static const float shade[4] = {0.0f, 0.0f, 0.0f, 0.8f};
    const float ink[4] = {(float)rgb[0] / 255.0f, (float)rgb[1] / 255.0f, (float)rgb[2] / 255.0f, 1.0f};
    const float offset = R_TextShadowOffset((float)h);
    const uint32_t n = text->count;
    for (uint32_t i = 0; i < n; ++i) {
        boot_glyph_quad(&vertices[slot][(size_t)4 * i], &text->glyphs[i], offset, offset, w, h, shade);
        boot_glyph_quad(&vertices[slot][(size_t)4 * (n + i)], &text->glyphs[i], 0.0f, 0.0f, w, h, ink);
    }
    for (uint32_t i = 0; i < 2 * n; ++i) {
        const uint32_t base = 4 * i, at = 6 * i;
        const uint32_t quad[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; ++k)
            indices[at + (uint32_t)k] = base + quad[k];
    }
    batches[slot] = (R_Batch){.first_index = 0, .index_count = 12 * n, .material_index = 0, .draw_state_index = 0};
    static R_DrawState glyph;
    glyph = R_DrawStateFromMaterial(&material);
    glyph.depth_test = false;
    glyph.depth_write = false;
    R_Pass pass;
    R_PassInit(&pass);
    pass.mesh = (R_Mesh){.vertices = vertices[slot], .vertex_count = (size_t)8 * n, .indices = indices,
                         .index_count = (size_t)12 * n, .textures = &boot_texture, .texture_count = 1,
                         .materials = &material, .material_count = 1,
                         .batches = &batches[slot], .batch_count = 1};
    pass.has_mesh = true;
    pass.draw_states = &glyph;
    pass.draw_state_count = 1;
    return R_SubmitPass(commands, &pass);
}

/**
 * Submits one frame of the loading screen over whatever the target holds: each line of the log, and the texts of the bar,
 * over a black patch that covers those of the frame before, the bar, and the percent on it.
 */
static bool boot_submit_scene(R_CommandList *commands, const SysBootScene *scene, uint32_t w, uint32_t h) {
    static const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    static R_Vertex erase[SYS_BOOT_LOG_LINES + 1][4]; /* the passes point at the quads until the frame is drawn */
    bool ok = true;
    for (uint32_t i = 0; ok && i < scene->count; ++i) {
        const SysBootRow *row = &scene->rows[i];
        uint8_t name[3], state[3];
        sys_boot_color(row->step, false, name);
        sys_boot_color(row->step, true, state);
        prewarm_quad(erase[i], row->patch, w, h, black, black);
        ok = boot_submit_quad(commands, erase[i]) && boot_submit_text(commands, &row->name, name, 2 * i, w, h) &&
             boot_submit_text(commands, &row->state, state, 2 * i + 1, w, h);
    }
    static R_Vertex bar_vertices[SYS_BAR_QUADS][4];
    SysBarQuad quads[SYS_BAR_QUADS];
    const uint32_t count = sys_progress_quads(&scene->bar, quads);
    if (ok && scene->percent.count) {
        prewarm_quad(erase[SYS_BOOT_LOG_LINES], scene->live_patch, w, h, black, black);
        ok = boot_submit_quad(commands, erase[SYS_BOOT_LOG_LINES]);
    }
    for (uint32_t i = 0; ok && i < count; ++i) {
        const float color[4] = {(float)quads[i].rgb[0] / 255.0f, (float)quads[i].rgb[1] / 255.0f,
                                (float)quads[i].rgb[2] / 255.0f, 1.0f};
        prewarm_quad(bar_vertices[i], quads[i].rect, w, h, color, color);
        ok = boot_submit_quad(commands, bar_vertices[i]);
    }
    if (ok && scene->percent.count) { /* the percent stands on the bar, so it is drawn after it */
        uint8_t white[3];
        sys_boot_color(SYS_BOOT_STEP_RUNNING, false, white);
        const SysBootText *const texts[] = {&scene->percent, &scene->activity};
        for (unsigned i = 0; ok && i < sizeof texts / sizeof texts[0]; ++i)
            ok = boot_submit_text(commands, texts[i], white, 2 * SYS_BOOT_LOG_LINES + i, w, h);
    }
    return ok;
}

enum { EXTRACT_TEXTURES = SYS_EXTRACT_SKINS - 1 }; /* of every skin but the flat one */
/* The materials of the extraction screen: flat, the font's atlas, the wordmark and the check mark, blended for the edges of
 * the letters. */
static const R_Material extract_materials[SYS_EXTRACT_SKINS] = {
    {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_BLEND},
    {.texture_index = 0, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_LINEAR,
     .alpha_mode = R_ALPHA_BLEND},
    {.texture_index = 1, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_LINEAR,
     .alpha_mode = R_ALPHA_BLEND},
    {.texture_index = 2, .wrap_u = R_WRAP_CLAMP, .wrap_v = R_WRAP_CLAMP, .filter = R_FILTER_LINEAR,
     .alpha_mode = R_ALPHA_BLEND},
};

/** Puts the atlas of the screen's font, its wordmark and its check mark on the device, once for each set of them. */
static bool extract_upload(const SysBootFont *font, const MoTechExtractFrame *frame, R_Texture textures[EXTRACT_TEXTURES]) {
    static uint8_t wordmark[4u * SYS_EXTRACT_WORDMARK_MAX_W * SYS_EXTRACT_WORDMARK_MAX_H];
    static uint8_t check[4u * SYS_EXTRACT_CHECK_MAX * SYS_EXTRACT_CHECK_MAX];
    uint32_t wide = 0, high = 0, check_w = 0, check_h = 0;
    sys_extract_wordmark_size(frame->wordmark, &wide, &high);
    sys_extract_check_size(frame, &check_w, &check_h);
    textures[0] = (R_Texture){.width = font->width, .height = font->height, .rgba8 = font->rgba};
    textures[1] = (R_Texture){.width = wide, .height = high, .rgba8 = wordmark};
    textures[2] = (R_Texture){.width = check_w, .height = check_h, .rgba8 = check};
    const bool marks_held = extract_uploaded_wide == wide && extract_uploaded_check == check_w;
    if (extract_uploaded_font == font->rgba && marks_held)
        return true;
    sys_extract_wordmark_draw(wordmark, wide, high);
    sys_extract_check_draw(check, check_w, check_h);
    static R_Vertex triangle[3];
    static const uint32_t triangle_indices[3] = {0, 1, 2};
    static const R_Batch batch = {.first_index = 0, .index_count = 3, .material_index = 1, .draw_state_index = 0};
    const R_Mesh resources = {.vertices = triangle, .vertex_count = 3, .indices = triangle_indices, .index_count = 3,
                              .textures = textures, .texture_count = EXTRACT_TEXTURES, .materials = extract_materials,
                              .material_count = SYS_EXTRACT_SKINS, .batches = &batch, .batch_count = 1};
    if (!Sys_SetRenderResources(&resources))
        return false;
    extract_uploaded_font = font->rgba;
    extract_uploaded_wide = wide;
    extract_uploaded_check = check_w;
    boot_font_uploaded = nullptr; /* the device holds the screen's textures now */
    return true;
}

/** Submits one picture of the extraction screen on a w by h target. */
static bool extract_submit(R_CommandList *commands, uint32_t w, uint32_t h) {
    static MoTechExtractFrame frame;
    static SysExtractPaint paint;
    static R_Vertex vertices[SYS_EXTRACT_QUADS * 4];
    static uint32_t indices[SYS_EXTRACT_QUADS * 6];
    static R_Batch batches[SYS_EXTRACT_QUADS];
    static R_Texture textures[EXTRACT_TEXTURES];
    static R_DrawState states[SYS_EXTRACT_SKINS];
    const SysBootFont *font = boot_extract_font;
    if (!font || motech_extract_screen_frame(boot_extract, (float)w, (float)h, &frame) != MOTECH_OK)
        return Sys_VideoFail("lay out the extraction screen");
    if (!extract_upload(font, &frame, textures))
        return false;
    sys_extract_paint(&frame, font, w, h, &paint);
    uint32_t batch_count = 0;
    for (uint32_t i = 0; i < paint.count; ++i) {
        const SysExtractQuad *q = &paint.quad[i];
        const float x0 = 2.0f * q->x / (float)w - 1.0f, x1 = 2.0f * (q->x + q->w) / (float)w - 1.0f;
        const float y0 = 1.0f - 2.0f * q->y / (float)h, y1 = 1.0f - 2.0f * (q->y + q->h) / (float)h;
        const float xs[4] = {x0, x1, x1, x0}, ys[4] = {y0, y0, y1, y1};
        const float us[4] = {q->u0, q->u1, q->u1, q->u0}, vs[4] = {q->v0, q->v0, q->v1, q->v1};
        for (int k = 0; k < 4; ++k)
            vertices[4u * i + (uint32_t)k] = (R_Vertex){.position = {xs[k], ys[k], 0.5f}, .uv = {us[k], vs[k]},
                                                        .color = {q->color.r, q->color.g, q->color.b, q->color.a}};
        static const uint32_t corners[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; ++k)
            indices[6u * i + (uint32_t)k] = 4u * i + corners[k];
        /* Neighbours of one skin share a batch, which keeps the order of the picture. */
        if (batch_count && batches[batch_count - 1u].material_index == (uint32_t)q->skin)
            batches[batch_count - 1u].index_count += 6u;
        else
            batches[batch_count++] = (R_Batch){.first_index = 6u * i, .index_count = 6u,
                                               .material_index = (uint32_t)q->skin, .draw_state_index = (uint32_t)q->skin};
    }
    for (int i = 0; i < SYS_EXTRACT_SKINS; ++i) {
        states[i] = R_DrawStateFromMaterial(&extract_materials[i]);
        states[i].depth_test = false;
        states[i].depth_write = false;
    }
    R_Pass pass;
    R_PassInit(&pass);
    pass.mesh = (R_Mesh){.vertices = vertices, .vertex_count = (size_t)4 * paint.count, .indices = indices,
                         .index_count = (size_t)6 * paint.count, .textures = textures, .texture_count = EXTRACT_TEXTURES,
                         .materials = extract_materials, .material_count = SYS_EXTRACT_SKINS,
                         .batches = batches, .batch_count = batch_count};
    pass.has_mesh = true;
    pass.draw_states = states;
    pass.draw_state_count = SYS_EXTRACT_SKINS;
    return R_SubmitPass(commands, &pass);
}

/** Tells the extraction screen that a shader of the prewarm is built now. */
static void extract_prewarm_step(uint32_t drawn, uint32_t of) {
    const uint32_t at = drawn < of ? drawn : of;
    const float part = of ? (float)at / (float)of : 1.0f;
    const MoTechExtractProgress step = {.activity = MOTECH_EXTRACT_INDEXING, .file = nullptr, .done = at,
                                        .total = of ? of : 1u,
                                        .fraction = EXTRACT_PREWARM_FROM + (1.0f - EXTRACT_PREWARM_FROM) * part};
    if (motech_extract_screen_progress(boot_extract, &step) != MOTECH_OK)
        Sys_Warn("video: the extraction screen refused a step of the prewarm");
}

uint64_t Sys_MemoryLimit(void) {
    const uint64_t limit = process_memory_limit_bytes();
    return limit ? limit : (uint64_t)SDL_GetSystemRAM() * 1024u * 1024u;
}

/** Reads the render size of the window. False for a window with no pixels. */
static bool window_target_size(uint32_t *w, uint32_t *h) {
    int window_w = 0, window_h = 0;
    if (!window_pixel_size(&window_w, &window_h))
        return false;
    Com_ScreenUpright(&window_w, &window_h);
    return render_size_for((uint32_t)window_w, (uint32_t)window_h, w, h);
}

/**
 * Fills the draw states of the prewarm from their table (sys_pipeline_states.h).
 *
 * @param material The material that each of them starts from.
 * @param states Receives SYS_PIPELINE_STATES states.
 * @param lit Receives whether each draws a lit pass, which a device without dynamic lights never does.
 * @return True when the table held every one.
 */
static bool prewarm_states(const R_Material *material, R_DrawState *states, bool *lit) {
    const bool draws_lights = gpu->draws_lights();
    for (uint32_t i = 0; i < SYS_PIPELINE_STATES; ++i) {
        SysPipelineState wanted;
        if (!sys_pipeline_state(i, &wanted))
            return Sys_VideoFail("read the prewarm state table");
        states[i] = R_DrawStateFromMaterial(material);
        states[i].combiner_mode = wanted.combiner;
        states[i].depth_test = wanted.depth_test;
        states[i].depth_write = wanted.depth_write;
        states[i].cull_mode = wanted.cull;
        states[i].blend_mode = wanted.blend;
        states[i].sampler.filter = wanted.filtered ? R_FILTER_LINEAR : R_FILTER_NEAREST;
        lit[i] = wanted.lit && draws_lights;
    }
    return true;
}

/** Puts the atlas of the loading bar on the device, unless the extraction screen draws, which uploads its own textures. */
static bool prewarm_font_upload(void) { return boot_extract || boot_font_upload(); }

/** Readies what a frame of the prewarm shows: a step of the extraction screen, or the scene of the loading bar. */
static bool prewarm_picture(SysBootScene *scene, uint32_t w, uint32_t h, uint32_t drawn, uint32_t prepared,
                            bool last) {
    if (boot_extract) {
        extract_prewarm_step(last ? prepared : drawn, prepared);
        return true;
    }
    const float raw_shown = !last && prepared ? (float)drawn / (float)prepared : 1.0f;
    SysBootLog log;
    sys_boot_log(&boot_plan, sys_boot_fraction(&boot_plan, SYS_BOOT_STAGE_SHADERS, raw_shown), &log);
    char activity[SYS_BOOT_TEXT_MAX + 1] = SYS_BOOT_READY;
    if (!last)
        Com_Text(activity, sizeof activity, "Shader %u of %u: %s", (unsigned)drawn + 1u,
                 (unsigned)SYS_PIPELINE_STATES,
                 sys_pipeline_state_name(drawn < SYS_PIPELINE_STATES ? drawn : SYS_PIPELINE_STATES - 1u));
    sys_boot_log_live(&log, activity, Sys_Nanoseconds() / 1000000u);
    return boot_scene(scene, w, h, &log);
}

/** What every frame of the prewarm draws from. */
typedef struct PrewarmAssets {
    const R_Mesh *mesh;
    R_DrawState *states;
    const bool *lit;
    uint32_t width;
    uint32_t height;
} PrewarmAssets;

/** How far the prewarm is. */
typedef struct PrewarmLoop {
    uint64_t memory_limit;
    uint64_t memory_start;
    uint64_t start_ns;
    uint64_t wait_start_ns;
    uint64_t took_ns;
    uint32_t prepared;
    uint32_t drawn;
    uint32_t in_frame;
    bool first;
    bool last;
    bool out_of_time;
    bool resized; /* the window changed shape, so the next frame draws a new target */
} PrewarmLoop;

/** Logs why the prewarm stops short, with the memory it measured, so a short prewarm names the limit that cut it. */
static void prewarm_log_memory_cut(const char *why, const PrewarmLoop *loop, uint64_t now) {
    Com_Note("video: pipeline prewarm %s at %u of %u states, %llu MiB at start, %llu MiB now, limit %llu MiB", why,
             loop->drawn, (unsigned)SYS_PIPELINE_STATES, (unsigned long long)(loop->memory_start >> 20u),
             (unsigned long long)(now >> 20u), (unsigned long long)(loop->memory_limit >> 20u));
}

/**
 * Gives the memory that a shader compile took and freed back to the system. A software Vulkan compiles on threads of its own, whose
 * heaps the C library of Linux keeps: 45 MiB after a first start, whose shader cache is empty, on a board that has 256. A start
 * that finds its shaders in the cache compiles little and has little to give.
 */
static void return_compiler_memory(void) {
#ifdef __GLIBC__
    (void)malloc_trim(0);
#endif
}

/** Cuts the states still to prepare when the memory they take leaves no room for more. */
static void prewarm_bound_memory(PrewarmLoop *loop) {
    return_compiler_memory();
    const bool more = !loop->out_of_time && loop->drawn < loop->prepared;
    const uint64_t now = process_rss_bytes();
    if (!loop->first && more && !sys_prewarm_may_continue(loop->memory_limit, loop->memory_start, now)) {
        prewarm_log_memory_cut("bounded by memory", loop, now);
        loop->prepared = loop->drawn;
    }
    const bool at_extra = loop->drawn == SYS_PIPELINE_STATES_FIRST && loop->drawn < loop->prepared;
    if (!loop->out_of_time && at_extra && !sys_prewarm_may_extend(loop->memory_limit, loop->memory_start, now)) {
        prewarm_log_memory_cut("leaves the states of the previews", loop, now);
        loop->prepared = loop->drawn;
    }
}

/** Gives the count of states the next frame carries, and marks the frame as the last one when nothing is left. */
static uint32_t prewarm_next_count(PrewarmLoop *loop) {
    const uint32_t stop = loop->drawn < SYS_PIPELINE_STATES_FIRST && loop->prepared > SYS_PIPELINE_STATES_FIRST
                              ? SYS_PIPELINE_STATES_FIRST
                              : loop->prepared;
    const uint32_t count = loop->first || loop->out_of_time
                               ? 0
                               : motech_gpu_prewarm_batch(MOTECH_GPU_PREWARM_STEP_NS, loop->took_ns, loop->in_frame,
                                                   stop - loop->drawn);
    loop->last = !loop->first && count == 0;
    return count;
}

/* The light set of the lit states. It has no light in it. Its shadow tier picks the lit body. */
static R_LightSet prewarm_lights = {.shadow_quality = R_SHADOW_HIGH};

void Sys_VideoSetPrewarmLights(uint32_t shadow_quality, bool dynamic) {
    /* A match with level lighting off draws no shadows, whatever the tier setting holds, and its edges are not soft. */
    prewarm_lights.shadow_quality = dynamic ? shadow_quality : R_SHADOW_OFF;
    prewarm_lights.soft = dynamic;
}

/** Submits one draw state as a pass on one pixel. */
static bool prewarm_state_pass(R_CommandList *commands, const R_Mesh *mesh, R_DrawState *state, bool lit) {
    /* A lit state needs normals and a light set. */
    static const float normals[6][3] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
    R_Pass pass;
    R_PassInit(&pass);
    pass.scissor = (R_Scissor){.x = 0, .y = 0, .width = 1, .height = 1, .enabled = true};
    pass.mesh = *mesh;
    pass.has_mesh = true;
    pass.draw_states = state;
    pass.draw_state_count = 1;
    if (lit) {
        pass.lit = true;
        pass.lights = &prewarm_lights;
        pass.mesh.normals = normals;
    }
    return R_SubmitPass(commands, &pass);
}

/**
 * Draws one frame of the prewarm: the states it carries under the loading screen.
 *
 * @param assets What the frame draws from.
 * @param loop How far the prewarm is.
 * @param scene The loading screen of this frame.
 * @param count The states the frame carries.
 * @param frame_start_ns Receives when the frame was handed on.
 * @return True when the frame was submitted and rendered.
 */
static bool prewarm_render(const PrewarmAssets *assets, const PrewarmLoop *loop, const SysBootScene *scene,
                           uint32_t count, uint64_t *frame_start_ns) {
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    R_CommandList commands;
    R_Begin(&commands, black);
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = loop->first || loop->resized ? R_CLEAR_ALL : R_CLEAR_NONE;
    memcpy(clear.clear_color, black, sizeof black);
    bool ok = R_SubmitPass(&commands, &clear);
    for (uint32_t i = 0; ok && i < count; ++i)
        ok = prewarm_state_pass(&commands, assets->mesh, &assets->states[loop->drawn + i],
                                assets->lit[loop->drawn + i]);
    ok = ok && (boot_extract ? extract_submit(&commands, assets->width, assets->height)
                             : boot_submit_scene(&commands, scene, assets->width, assets->height));
    *frame_start_ns = Sys_Nanoseconds();
    if (loop->first && loop->wait_start_ns == 0)
        Com_Note("video: pipeline prewarm first frame begins");
    frame_skipped = false;
    SDL_PumpEvents(); /* a window shown by the platform is ready for an image once its events are handled */
    ok = ok && Sys_Render(&commands);
    R_Free(&commands);
    return ok;
}

/**
 * Waits a moment after a frame that got no swapchain image, so it is tried again.
 *
 * @param loop How far the prewarm is.
 * @return False when the wait has run out, and the rest of the prewarm stays lazy.
 */
static bool prewarm_wait_for_image(PrewarmLoop *loop) {
    if (loop->wait_start_ns == 0)
        loop->wait_start_ns = Sys_Nanoseconds();
    if (motech_gpu_prewarm_spent(Sys_Nanoseconds(), loop->wait_start_ns, MOTECH_GPU_PREWARM_WINDOW_NS)) {
        Sys_Warn("video: pipeline prewarm stopped, the window or the GPU gave no room for a frame");
        return false;
    }
    SDL_Delay(5);
    loop->last = false; /* the last frame is drawn again too, the loop must not end on its skipped try */
    return true;
}

/** Counts a frame that was drawn and stops the states past the first ones when their time is spent. */
static void prewarm_count_frame(PrewarmLoop *loop, uint32_t count, uint64_t frame_start_ns) {
    loop->wait_start_ns = 0;
    loop->took_ns = Sys_Nanoseconds() - frame_start_ns;
    if (loop->drawn == 0 && count == 0 && loop->first) { /* the first frame builds the targets and the first shader */
        Com_Note("video: pipeline prewarm first frame took %llu ms", (unsigned long long)(loop->took_ns / 1000000u));
    }
    loop->drawn += count;
    loop->in_frame = count;
    loop->first = false;
    loop->resized = false;
    const bool may_stop = loop->drawn >= SYS_PIPELINE_STATES_FIRST && loop->drawn < loop->prepared;
    if (!loop->out_of_time && may_stop &&
        motech_gpu_prewarm_spent(Sys_Nanoseconds(), loop->start_ns, MOTECH_GPU_PREWARM_BUDGET_NS)) {
        loop->out_of_time = true;
        Com_Note("video: pipeline prewarm drew %u of %u states within its time", loop->drawn, loop->prepared);
    }
}

/** Lays the next frame out for the size the window has now: a rotated or resized window has a new target. */
static void prewarm_follow_window(PrewarmAssets *assets, PrewarmLoop *loop) {
    uint32_t w = 0, h = 0;
    if (!window_target_size(&w, &h))
        return;
    const bool same = w == assets->width && h == assets->height;
    if (same)
        return;
    assets->width = w;
    assets->height = h;
    loop->resized = true;
}

/**
 * Runs the frames of the prewarm. The first clears the target and draws the empty bar. Each later frame carries as many
 * states as fit in a progress step of wall time (motech/gpu_prewarm.h) and draws the bar again over the last one (each text
 * over a black patch, so the old one is covered), with no clear, so a slow device does not clear a full target for every
 * state. The last frame shows the full bar, after the states or when the loop ran out of its time, and the states not
 * drawn are built when first used.
 *
 * @param assets What the frames draw from.
 * @param loop How far the prewarm is.
 * @return True when the frames drew, or when the loop ended early on time or memory.
 */
static bool prewarm_frames(PrewarmAssets *assets, PrewarmLoop *loop) {
    bool ok = true;
    while (ok && !loop->last) {
        prewarm_bound_memory(loop);
        const uint32_t count = prewarm_next_count(loop);
        prewarm_follow_window(assets, loop);
        SysBootScene scene = {0};
        if (!prewarm_picture(&scene, assets->width, assets->height, loop->drawn, loop->prepared, loop->last))
            return false;
        uint64_t frame_start_ns = 0;
        ok = prewarm_render(assets, loop, &scene, count, &frame_start_ns);
        if (ok && frame_skipped) {
            /* No swapchain image yet: try this frame again for a short while, then leave the rest of the prewarm lazy. */
            if (!prewarm_wait_for_image(loop))
                break;
            continue;
        }
        prewarm_count_frame(loop, count, frame_start_ns);
    }
    return ok;
}

/**
 * Draws each prewarm draw state once, a frame at a time, under the loading bar (sys_boot_bar.h). A device that builds
 * a state's shader when it first runs it (a software Vulkan, a GL driver) takes seconds on a slow core for each new
 * state and stalls a frame mid game. Each state is drawn as a triangle of each winding on one pixel, and the frame shows
 * the loading screen on black filled to the states drawn before it, so a slow start shows smooth progress. A last frame
 * shows the full bar. The states stop when the memory taken is half the room the process had, and those past the first
 * ones also when their time is spent. The rest are made when first used.
 *
 * @return True when the frames drew, or when the loop ended early on time or memory.
 */
static bool prewarm_pipelines(void) {
    if (!window_gpu_ready())
        return false;
    enum { kStates = SYS_PIPELINE_STATES };
    const uint64_t memory_limit = process_memory_limit_bytes();
    const uint64_t memory_start = process_rss_bytes();
    uint32_t w = 0, h = 0;
    if (!window_target_size(&w, &h))
        return Sys_VideoFail("size the prewarm frames");
    if (!prewarm_font_upload())
        return false;
    /* Both windings, so a state that culls one side still draws the other. Clip space, covering the whole target. Black,
     * so what shows is the backdrop. */
    static const R_Vertex vertices[6] = {
        {.position = {-1.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}}, {.position = {3.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}},
        {.position = {-1.0f, 3.0f, 0.5f}, .color = {0, 0, 0, 1}},  {.position = {-1.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}},
        {.position = {-1.0f, 3.0f, 0.5f}, .color = {0, 0, 0, 1}},  {.position = {3.0f, -1.0f, 0.5f}, .color = {0, 0, 0, 1}}};
    static const uint32_t indices[6] = {0, 1, 2, 3, 4, 5};
    static const R_Material material = {.texture_index = R_TEXTURE_NONE, .alpha_mode = R_ALPHA_OPAQUE};
    static const R_Batch batch = {.first_index = 0, .index_count = 6, .material_index = 0, .draw_state_index = 0};
    const R_Mesh mesh = {.vertices = vertices, .vertex_count = 6, .indices = indices, .index_count = 6,
                         .materials = &material, .material_count = 1, .batches = &batch, .batch_count = 1};
    bool lit[kStates];
    R_DrawState *states = SDL_calloc(kStates, sizeof(*states));
    if (!states)
        return Sys_VideoFail("allocate prewarm states");
    if (!prewarm_states(&material, states, lit)) {
        SDL_free(states);
        return false;
    }
    PrewarmAssets assets = {.mesh = &mesh, .states = states, .lit = lit, .width = w, .height = h};
    PrewarmLoop loop = {.memory_limit = memory_limit, .memory_start = memory_start, .start_ns = Sys_Nanoseconds(),
                        .prepared = kStates, .first = true};
    const bool ok = prewarm_frames(&assets, &loop);
    SDL_free(states);
    return ok;
}

bool Sys_VideoDrawLoadingBar(const SysBootLog *log) {
    if (!window_gpu_ready())
        return true;
    uint32_t w = 0, h = 0;
    if (!window_target_size(&w, &h))
        return false;
    if (!boot_font_upload())
        return false;
    SysBootScene scene;
    if (!log || !boot_scene(&scene, w, h, log))
        return false;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    R_CommandList commands;
    R_Begin(&commands, black);
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = R_CLEAR_ALL;
    memcpy(clear.clear_color, black, sizeof black);
    bool ok = R_SubmitPass(&commands, &clear) && boot_submit_scene(&commands, &scene, w, h);
    prewarm_no_wait = true;
    frame_skipped = false;
    SDL_PumpEvents();
    ok = ok && Sys_Render(&commands);
    prewarm_no_wait = false;
    R_Free(&commands);
    return ok;
}

bool Sys_VideoDrawExtract(void) {
    const bool drawable = !sys_headless && gpu_ready;
    if (!drawable || !sys_window || !boot_extract)
        return true;
    uint32_t w = 0, h = 0;
    if (!window_target_size(&w, &h))
        return false;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    R_CommandList commands;
    R_Begin(&commands, black);
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = R_CLEAR_ALL;
    memcpy(clear.clear_color, black, sizeof black);
    bool ok = R_SubmitPass(&commands, &clear) && extract_submit(&commands, w, h);
    prewarm_no_wait = true;
    frame_skipped = false;
    SDL_PumpEvents();
    ok = ok && Sys_Render(&commands);
    prewarm_no_wait = false;
    R_Free(&commands);
    return ok;
}

bool Sys_VideoPresentRgba(const uint8_t *rgba, uint32_t width, uint32_t height) {
    const bool no_picture = !rgba || !width || !height;
    if (!window_gpu_ready() || no_picture)
        return false;
    static const uint32_t quad_indices[6] = {0, 1, 2, 0, 2, 3};
    const R_Texture tex = {
        .width = width,
        .height = height,
        .rgba8 = rgba,
    };
    const R_Material material = {
        .texture_index = 0,
        .wrap_u = R_WRAP_CLAMP,
        .wrap_v = R_WRAP_CLAMP,
        .filter = R_FILTER_NEAREST,
        .alpha_mode = R_ALPHA_OPAQUE,
    };
    const R_Batch batch = {.first_index = 0, .index_count = 6, .material_index = 0, .draw_state_index = 0};
    const R_Vertex verts[4] = {
        {.position = {-1.0f, 1.0f, 0.5f}, .uv = {0.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
        {.position = {1.0f, 1.0f, 0.5f}, .uv = {1.0f, 0.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
        {.position = {1.0f, -1.0f, 0.5f}, .uv = {1.0f, 1.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
        {.position = {-1.0f, -1.0f, 0.5f}, .uv = {0.0f, 1.0f}, .color = {1.0f, 1.0f, 1.0f, 1.0f}},
    };
    const R_Mesh mesh = {
        .vertices = verts,
        .vertex_count = 4,
        .indices = quad_indices,
        .index_count = 6,
        .materials = &material,
        .material_count = 1,
        .batches = &batch,
        .batch_count = 1,
        .textures = &tex,
        .texture_count = 1,
    };
    /* The picture takes the place of the textures of the bar and of the extraction screen, so the next one uploads its own
     * again. */
    boot_font_uploaded = nullptr;
    extract_uploaded_font = nullptr;
    if (!Sys_SetRenderResources(&mesh))
        return false;
    R_DrawState flat = R_DrawStateFromMaterial(&material);
    flat.depth_test = false;
    flat.depth_write = false;
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    R_CommandList commands;
    R_Begin(&commands, black);
    R_Pass clear;
    R_PassInit(&clear);
    clear.clear_flags = R_CLEAR_ALL;
    memcpy(clear.clear_color, black, sizeof black);
    bool ok = R_SubmitPass(&commands, &clear);
    if (ok) {
        R_Pass pass;
        R_PassInit(&pass);
        pass.mesh = mesh;
        pass.has_mesh = true;
        pass.draw_states = &flat;
        pass.draw_state_count = 1;
        ok = R_SubmitPass(&commands, &pass);
    }
    ok = ok && Sys_Render(&commands);
    R_Free(&commands);
    return ok;
}

bool Sys_PrewarmPipelines(void) {
    prewarm_no_wait = true;
    const bool ok = prewarm_pipelines();
    prewarm_no_wait = false;
    return ok;
}

/**
 * Counts the displays and finds the one the window is on.
 *
 * @param info Receives the count and the index of the window's display.
 * @return The window's display, 0 when SDL gives none.
 */
static SDL_DisplayID describe_window_monitor(Sys_DisplayInfo *info) {
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    info->monitor_count = count > 0 ? (uint32_t)count : 0u;
    const SDL_DisplayID current = SDL_GetDisplayForWindow(sys_window);
    for (int i = 0; displays && i < count; ++i)
        if (displays[i] == current)
            info->monitor = (uint32_t)i;
    SDL_free(displays);
    return current;
}

bool Sys_GetDisplayInfo(Sys_DisplayInfo *info) {
    if (!info || sys_headless || !sys_window)
        return false;
    *info = (Sys_DisplayInfo){0};
    const SDL_DisplayID current = describe_window_monitor(info);
    const SDL_DisplayMode *mode = current ? SDL_GetCurrentDisplayMode(current) : NULL;
    if (mode) {
        info->desktop_width = mode->w > 0 ? (uint32_t)mode->w : 0u;
        info->desktop_height = mode->h > 0 ? (uint32_t)mode->h : 0u;
        info->refresh_hz = mode->refresh_rate;
    }
    Sys_GpuInfo described = {0};
    if (gpu_ready && gpu->info(&described)) {
        info->max_texture = described.max_texture;
        info->software = described.software;
    }
    info->vsync_available = Sys_PresentModeSupported(SYS_PRESENT_VSYNC);
    info->vrr_available = Sys_PresentModeSupported(SYS_PRESENT_IMMEDIATE) || Sys_PresentModeSupported(SYS_PRESENT_MAILBOX);
    info->fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0;
    info->mode = Sys_WindowModeOf(info->fullscreen, info->fullscreen && SDL_GetWindowFullscreenMode(sys_window) != NULL);
    info->paused = Sys_VideoPaused();
    return true;
}

bool Sys_GetDisplayModes(MoTechDisplayMode *modes, size_t capacity, size_t *count) {
    const bool wanted = modes && count;
    if (!wanted || sys_headless || !sys_window)
        return false;
    int total = 0;
    SDL_DisplayMode **listed = SDL_GetFullscreenDisplayModes(SDL_GetDisplayForWindow(sys_window), &total);
    if (!listed)
        return Sys_VideoFail("list display modes");
    const bool fits = total >= 0 && (size_t)total <= capacity;
    for (int i = 0; fits && i < total; ++i) {
        const SDL_DisplayMode *mode = listed[i];
        const float rate = mode->refresh_rate > 0.0f ? mode->refresh_rate : 0.0f;
        modes[i] = (MoTechDisplayMode){.width = (uint32_t)mode->w,
                                       .height = (uint32_t)mode->h,
                                       .refresh_mhz = (uint32_t)lroundf(rate * (float)MOTECH_MILLIHERTZ_PER_HERTZ)};
    }
    SDL_free((void *)listed);
    if (fits)
        *count = (size_t)total;
    return fits;
}

bool Sys_VideoPaused(void) { return !sys_headless && sys_window && SDL_GetAtomicInt(&window_paused) != 0; }

bool Sys_SetMonitor(uint32_t monitor) {
    if (sys_headless || !sys_window)
        return false;
    int count = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&count);
    const bool ok = displays && monitor < (uint32_t)count &&
                    SDL_SetWindowPosition(sys_window, (int)SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]),
                                          (int)SDL_WINDOWPOS_CENTERED_DISPLAY(displays[monitor]));
    SDL_free(displays);
    return ok;
}

void Sys_SetLifecycleHook(Sys_LifecycleHook hook, void *context) {
    lifecycle_hook = hook;
    lifecycle_context = context;
}
uint64_t Sys_LifecycleEpoch(void) { return lifecycle_epoch; }

/** Describes one display: its name, its current mode and whether it is the primary one. */
static void describe_monitor(Sys_MonitorInfo *m, SDL_DisplayID display, SDL_DisplayID primary) {
    *m = (Sys_MonitorInfo){0};
    const char *name = SDL_GetDisplayName(display);
    Com_Text(m->name, sizeof(m->name), "%s", name ? name : "");
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(display);
    if (mode) {
        m->width = mode->w > 0 ? (uint32_t)mode->w : 0u;
        m->height = mode->h > 0 ? (uint32_t)mode->h : 0u;
        m->refresh_hz = mode->refresh_rate;
    }
    m->primary = display == primary;
}

bool Sys_GetTopology(Sys_MonitorInfo *monitors, size_t capacity, size_t *count, char *renderer, size_t renderer_size,
                     char *adapter, size_t adapter_size) {
    if (sys_headless || !sys_window || !count)
        return false;
    int total = 0;
    SDL_DisplayID *displays = SDL_GetDisplays(&total);
    if (!displays)
        return Sys_VideoFail("list displays");
    const SDL_DisplayID primary = SDL_GetPrimaryDisplay();
    *count = (size_t)total;
    for (int i = 0; monitors && (size_t)i < capacity && i < total; ++i)
        describe_monitor(&monitors[i], displays[i], primary);
    SDL_free(displays);
    Sys_GpuInfo described = {0};
    const bool known = gpu_ready && gpu->info(&described);
    if (renderer && renderer_size)
        Com_Text(renderer, renderer_size, "%s", known ? described.renderer : "");
    if (adapter && adapter_size)
        Com_Text(adapter, adapter_size, "%s", known ? described.adapter : "");
    return true;
}

/* Puts the window in the fullscreen state of a plan. Exclusive holds the desktop mode of the window's display. */
static bool window_enter_fullscreen(const Sys_WindowPlan *plan) {
    SDL_DisplayMode wanted;
    if (plan->exclusive) {
        const SDL_DisplayID display = SDL_GetDisplayForWindow(sys_window);
        const SDL_DisplayMode *desktop = display ? SDL_GetDesktopDisplayMode(display) : NULL;
        if (!desktop ||
            !SDL_GetClosestFullscreenDisplayMode(display, desktop->w, desktop->h, desktop->refresh_rate, true, &wanted))
            return false;
    }
    return SDL_SetWindowFullscreenMode(sys_window, plan->exclusive ? &wanted : NULL) &&
           SDL_SetWindowFullscreen(sys_window, true);
}

/** The window as it was before a display request, which a refused request puts back. */
typedef struct WindowState {
    SDL_DisplayMode mode;
    int width;
    int height;
    bool fullscreen;
    bool exclusive;
} WindowState;

/** Keeps the fullscreen state, the fullscreen mode and the size of the window. */
static void window_state_hold(WindowState *held) {
    *held = (WindowState){.fullscreen = (SDL_GetWindowFlags(sys_window) & SDL_WINDOW_FULLSCREEN) != 0};
    const SDL_DisplayMode *mode = SDL_GetWindowFullscreenMode(sys_window);
    held->exclusive = mode != NULL;
    if (mode)
        held->mode = *mode;
    (void)SDL_GetWindowSize(sys_window, &held->width, &held->height);
}

/** Puts the window back. Each step is tried even after one is refused, and the refusal that was met stays reported. */
static void window_state_restore(const WindowState *held) {
    (void)SDL_SetWindowFullscreen(sys_window, false);
    (void)SDL_SyncWindow(sys_window);
    if (held->width > 0 && held->height > 0) {
        (void)SDL_SetWindowSize(sys_window, held->width, held->height);
        (void)SDL_SyncWindow(sys_window);
    }
    (void)SDL_SetWindowFullscreenMode(sys_window, held->exclusive ? &held->mode : NULL);
    if (held->fullscreen) {
        (void)SDL_SetWindowFullscreen(sys_window, true);
        (void)SDL_SyncWindow(sys_window);
    }
}

/** Gives the window the size a request asks for. */
static bool window_request_size(const Sys_DisplayRequest *request) {
    const bool fits = request->width <= INT32_MAX && request->height <= INT32_MAX;
    int wanted_w = fits ? (int)request->width : 0;
    int wanted_h = fits ? (int)request->height : 0;
    window_within(&wanted_w, &wanted_h);
    return fits && SDL_SetWindowSize(sys_window, wanted_w, wanted_h) && SDL_SyncWindow(sys_window);
}

/**
 * Moves the window to the state of a plan.
 *
 * @param request The request, for its window size.
 * @param plan The fullscreen state asked for.
 * @param keeps_window True when the window already is in that state.
 * @return True when the window took every step.
 */
static bool window_apply_plan(const Sys_DisplayRequest *request, const Sys_WindowPlan *plan, bool keeps_window) {
    if (keeps_window)
        return true;
    /* A window size only takes while windowed, so leave fullscreen first and enter it last. */
    if (!SDL_SetWindowFullscreen(sys_window, false) || !SDL_SyncWindow(sys_window))
        return false;
    const bool sized = request->width && request->height;
    if (sized && !window_request_size(request))
        return false;
    if (!plan->fullscreen)
        return true;
    return window_enter_fullscreen(plan) && SDL_SyncWindow(sys_window);
}

/** Makes the render target the window state asks for now, so a size the device cannot make fails here. */
static bool display_target_now(void) {
    uint32_t pixel_w = 0, pixel_h = 0, target_w = 0, target_h = 0;
    if (!gpu_ready || !Sys_VideoSize(&pixel_w, &pixel_h))
        return true;
    if (!render_size_for(pixel_w, pixel_h, &target_w, &target_h))
        return Sys_VideoFail("apply display render size");
    return ensure_target(target_w, target_h);
}

/**
 * Applies a request whose window and mode were checked, and puts the old state back when a step is refused.
 *
 * @param request The request.
 * @return True when the window and the render target took the request.
 */
static bool display_apply_window(const Sys_DisplayRequest *request) {
    WindowState held;
    window_state_hold(&held);
    Sys_WindowPlan plan = {0};
    (void)Sys_WindowPlanFor(request->mode, &plan);
    const uint32_t old_fixed_w = fixed_width, old_fixed_h = fixed_height;
    /* A window already in the fullscreen state asked for stays in it: a repeated request never shows the desktop. */
    const bool keeps_window = plan.fullscreen && held.fullscreen && plan.exclusive == held.exclusive;
    bool ok = window_apply_plan(request, &plan, keeps_window);
    if (ok) {
        fixed_width = fixed_height = 0;
        ok = display_target_now();
    } else {
        (void)Sys_VideoFail("apply display window");
    }
    if (!ok) {
        fixed_width = old_fixed_w;
        fixed_height = old_fixed_h;
        if (!keeps_window)
            window_state_restore(&held);
    }
    return ok;
}

/** Refuses a request that has no window to act on or names no window mode. */
static bool display_request_valid(const Sys_DisplayRequest *request) {
    if (!request || sys_headless || !sys_window) {
        Com_Text(last_error, sizeof(last_error), "video: apply display: no window");
        return false;
    }
    if (!Sys_WindowPlanFor(request->mode, &(Sys_WindowPlan){0})) {
        Com_Text(last_error, sizeof(last_error), "video: apply display: no such window mode");
        return false;
    }
    return true;
}

bool Sys_ApplyDisplay(const Sys_DisplayRequest *request, char *error, size_t error_size) {
    if (error && error_size)
        error[0] = '\0';
    const bool ok = display_request_valid(request) && display_apply_window(request);
    if (!ok && error && error_size)
        Com_Text(error, error_size, "%s", last_error);
    cache_window_size(0, 0);
    return ok;
}

/**
 * Shows the last rendered target again, as a new window frame, without drawing any pass.
 *
 * @return True when shown, or when the device has no swapchain to show it on.
 */
static bool present_masked(void) {
    const bool no_target = !has_frame || !target_valid;
    if (sys_headless || !gpu_ready || no_target)
        return false;
    Sys_VideoStageSet("present");
    const bool ok = gpu->present(present_mode);
    Sys_VideoStageSet("idle");
    return ok;
}

bool Sys_ArmCapture(void) {
    if (sys_headless || !gpu_ready)
        return false;
    return gpu->arm_capture();
}
bool Sys_CapturePending(void) { return gpu_ready && gpu->capture_pending(); }

/* Reads the armed capture when its frame has finished on the GPU. It never waits: false means not ready yet or nothing
 * armed, and the caller asks again after a later frame. */
bool Sys_ReadArmedCapture(unsigned char **out_rgb, uint32_t *out_w, uint32_t *out_h) {
    const bool no_out = !out_rgb || !out_w || !out_h;
    if (no_out || !gpu_ready)
        return false;
    return gpu->read_armed(out_rgb, out_w, out_h);
}

/**
 * Makes the device current on the calling thread. r_smp calls it on the render thread before a draw.
 *
 * @return True when the device is current here, or needs no binding.
 */
bool Sys_VideoBindThread(void) { return !gpu || gpu->bind_thread(); }

/**
 * Releases the device from the calling thread.
 */
void Sys_VideoUnbindThread(void) {
    if (gpu)
        gpu->unbind_thread();
}

void Sys_VideoShutdown(void) {
    SDL_RemoveEventWatch(video_event_watch, NULL);
    if (gpu) {
        char ignored[64];
        gpu->close();
        (void)gpu->select("auto", "auto", ignored, sizeof ignored);
    }
    Com_Text(backend_renderer, sizeof backend_renderer, "auto");
    Com_Text(backend_adapter, sizeof backend_adapter, "auto");
    if (sys_window)
        SDL_DestroyWindow(sys_window);
    gpu = NULL;
    gpu_ready = false;
    sys_window = NULL;
    SDL_SetAtomicInt(&cached_window_w, 0);
    SDL_SetAtomicInt(&cached_window_h, 0);
    target_valid = false;
    target_width = target_height = 0;
    target_msaa = 1;
    msaa_samples = 1;
    device_edge = 0;
    fixed_width = fixed_height = 0;
    render_aspect = 0;
    failed_width = 0;
    has_frame = false;
    resources_ready = false;
    resources_count = 0;
    headless_stats = (R_RenderStats){0};
    headless_has_stats = false;
    present_mode = SYS_PRESENT_VSYNC;
}

/**
 * Runs the pending startup task once.
 *
 * @return True when the task is ready or none is pending, false when it ended or failed the start.
 */
static bool run_startup_task(void) {
    if (!startup_task_fn)
        return true;
    Sys_StartupTaskFn fn = startup_task_fn;
    void *ctx = startup_task_ctx;
    startup_task_fn = nullptr;
    startup_task_ctx = nullptr;
    Com_Note("video: starting the startup task");
    const Sys_StartupResult result = fn(ctx);
    startup_ended = result == SYS_STARTUP_ENDED;
    return result == SYS_STARTUP_READY;
}

/**
 * Sizes the automatic window from the usable desktop of a display.
 *
 * @param display The display.
 * @param width Receives the width in window coordinates.
 * @param height Receives the height in window coordinates.
 * @return False when the display gives no usable bounds.
 */
static bool auto_window_size(SDL_DisplayID display, uint32_t *width, uint32_t *height) {
    SDL_Rect usable;
    const bool bounded = display && SDL_GetDisplayUsableBounds(display, &usable) && usable.w > 0;
    const bool sized = bounded && usable.h > 0 &&
                       Sys_AutoWindowSize((uint32_t)usable.w, (uint32_t)usable.h, width, height);
    if (!sized)
        return Sys_VideoFail("size the automatic window");
    return true;
}

bool Sys_WindowAutoSize(uint32_t *width, uint32_t *height) {
    const bool no_out = !width || !height;
    if (sys_headless || !sys_window || no_out)
        return false;
    return auto_window_size(SDL_GetDisplayForWindow(sys_window), width, height);
}

/**
 * Creates the window of the start and enters the fullscreen state of its plan.
 *
 * @param title The window title.
 * @param width The window width.
 * @param height The window height.
 * @param plan The fullscreen state from the first frame.
 * @return True when the window exists.
 */
static bool window_create(const char *title, int width, int height, const Sys_WindowPlan *plan) {
    sys_window = SDL_CreateWindow(title, width, height,
                                  Sys_GpuWindowFlags() | (plan->fullscreen ? SDL_WINDOW_FULLSCREEN : 0u));
    if (!sys_window)
        return Sys_VideoFail("create window");
    if (plan->fullscreen) {
        /* The start frames are laid out for the size the window has, so wait for the platform to give it. */
        if (!window_enter_fullscreen(plan))
            Sys_Warn("video: fullscreen is refused, keeping the current window");
        else if (!SDL_SyncWindow(sys_window))
            Com_Note("video: the fullscreen window has not settled yet");
    }
    return true;
}

/**
 * Makes the window and the device and draws the loading bar frames.
 *
 * @param title The window title.
 * @param width The window width, 0 with a height of 0 for the automatic size.
 * @param height The window height.
 * @param mode The window mode from the first frame.
 * @return True when the window and the device are ready.
 */
static bool video_init_masked(const char *title, int width, int height, Sys_WindowMode mode) {
    Com_Note("video: creating the window");
    if (hold_windowed)
        mode = SYS_WINDOW_WINDOWED;
    hold_windowed = false;
    Sys_WindowPlan plan = {0};
    if (!Sys_WindowPlanFor(mode, &plan)) {
        SDL_strlcpy(last_error, "video: create window: no such window mode", sizeof(last_error));
        return false;
    }
    if (!width && !height) {
        uint32_t auto_w = 0, auto_h = 0;
        if (!auto_window_size(SDL_GetPrimaryDisplay(), &auto_w, &auto_h))
            return false;
        width = (int)auto_w;
        height = (int)auto_h;
    }
    window_within(&width, &height);
    if (!window_create(title, width, height, &plan))
        return false;
    cache_window_size(width, height);
    (void)SDL_AddEventWatch(video_event_watch, NULL);
    gpu = Sys_GpuBackend();
    const char *driver = SDL_GetCurrentVideoDriver();
    const bool dummy = driver && !strcmp(driver, "dummy");
    char error[512] = "";
    if (!gpu->open(sys_window, dummy, error, sizeof error)) {
        gpu_need = gpu->needs();
        return false;
    }
    Sys_GpuInfo opened = {0};
    device_edge = !dummy && gpu->info(&opened) ? opened.max_texture : 0u;
    /* Input and audio need a window, but the dummy driver has no GPU surface. */
    if (dummy)
        return run_startup_task();
    gpu_ready = true;
    if (!run_startup_task())
        return false;
    /* A failed prewarm costs the first draw of each state later and nothing else. */
    const uint64_t prewarm_ns = Sys_Nanoseconds();
    if (!Sys_PrewarmPipelines())
        Sys_Warn("video: pipeline prewarm did not finish");
    Sys_VideoSetBootSteps(nullptr);
    Sys_VideoSetBootExtract(nullptr, nullptr);
    extract_uploaded_font = nullptr;
    Com_Note("video: pipeline prewarm took %llu ms", (unsigned long long)((Sys_Nanoseconds() - prewarm_ns) / 1000000u));
    return true;
}

/* The guest runs with floating point traps on. A driver divides by zero and overflows on purpose, so the window and
 * render calls run with the traps masked and put the caller's environment back, whatever scope the caller is in. */
bool Sys_VideoInit(const char *title, int width, int height, Sys_WindowMode mode) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = video_init_masked(title, width, height, mode);
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Present(void) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = present_masked();
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Draw(const R_CommandList *commands) {
    fenv_t saved;
    const bool held = feholdexcept(&saved) == 0;
    const bool ok = render_masked(commands);
    Sys_VideoStageSet("idle");
    if (held)
        (void)fesetenv(&saved);
    return ok;
}
bool Sys_Render(const R_CommandList *commands) {
    frame_skipped = false;
    if (!Sys_Draw(commands))
        return false;
    /* A headless run has no window, and a draw that was skipped (the prewarm's busy GPU) has nothing to show. */
    return sys_headless || frame_skipped || Sys_Present();
}
